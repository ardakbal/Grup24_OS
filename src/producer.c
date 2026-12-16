#define _POSIX_C_SOURCE 200809L
#include "producer.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <time.h>

/* Log kilidi tek bir satırı korur. Log kilidini tutarken hiçbir tampon
 * kilidi istenmez. Böylece loglama yeni bir kilit döngüsü oluşturmaz. */
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Duvar saati değişse bile süre ölçümleri geriye gitmemelidir. */
static uint64_t now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

/* Damga, monoton saat başlangıcından itibaren saniye ve mikrosaniyedir. */
static void log_event(const char *name, const char *event, const char *detail,
                      const int *value)
{
    pthread_mutex_lock(&log_mutex);
    uint64_t t = now_us();
    printf("[%" PRIu64 ".%06" PRIu64 "] %s | %s | %s",
           t / 1000000, t % 1000000, name, event, detail);
    if (value)
        printf(" | öğe=%d", *value);
    putchar('\n');
    pthread_mutex_unlock(&log_mutex);
}

/* İzleyici, aynı döngüyü her taramada tekrar saymadan yeni tespitte çağırır. */
void worker_log_deadlock(const char *chain)
{
    log_event("İzleyici", "DEADLOCK", chain, NULL);
}

/* Bekleyen yazıcıları ve okuyucuları birlikte uyandırır. Kapalı bayrağı
 * koşullarla aynı mutex altında değiştirilir, uyanma bildirimi kaybolmaz. */
void worker_buffer_close(WorkerBuffer *b)
{
    pthread_mutex_lock(&b->mutex);
    b->closed = true;
    pthread_cond_broadcast(&b->not_empty);
    pthread_cond_broadcast(&b->not_full);
    pthread_mutex_unlock(&b->mutex);
}

/* Kuyruk belleğinin sahibi ana programdır. Burada sadece kilitler temizlenir. */
void worker_buffer_destroy(WorkerBuffer *b)
{
    pthread_cond_destroy(&b->not_empty);
    pthread_cond_destroy(&b->not_full);
    pthread_mutex_destroy(&b->mutex);
}

/* Uzun hesaplamaları kısa dilimlere bölerek kapanmaya hızlı yanıt veririz.
 * Uyku sırasında tampon kilidi tutulmaz. Sinyal keserse kalan süre uyunur. */
bool worker_delay(WorkerArgs *w, WorkerBuffer *b)
{
    unsigned left = w->delay_ms;
    while (left) {
        if (b->closed)
            return false;
        unsigned ms = left > 50 ? 50 : left;
        struct timespec delay = {0, (long)ms * 1000000L};
        while (nanosleep(&delay, &delay) != 0) {
            if (errno != EINTR) {
                w->error = errno;
                return false;
            }
        }
        left -= ms;
    }
    return !b->closed;
}

/* Sadece çekişmeli kilit ve koşul beklemelerini sayarız. Normal işlem,
 * hesaplama uykusu ve log yazımı bloke süresine doğrudan eklenmez. */
static void record_wait(WorkerArgs *w, uint64_t start)
{
    w->metrics.blocked_us += now_us() - start;
    w->metrics.waits++;
}

/* Kontrol ve aktarım tek kritik bölgededir. Koşul beklerken mutex otomatik
 * bırakılır ve dönüşte yeniden alınır. Başka bir iş parçacığı önce davranmış
 * olabileceği için her uyanışta kuyruk işlemini yeniden deneriz. */
bool worker_transfer(WorkerArgs *w, WorkerBuffer *b, int *value, bool push)
{
    int rc = pthread_mutex_trylock(&b->mutex);
    if (rc == EBUSY) {
        uint64_t start = now_us();
        rc = pthread_mutex_lock(&b->mutex);
        record_wait(w, start);
    }
    if (rc) {
        w->error = rc;
        return false;
    }
    log_event(w->name, "kilidi aldı", b->name, NULL);
    bool done = false;
    while (!b->closed) {
        done = push ? b->try_push(b->queue, *value) : b->try_pop(b->queue, value);
        if (done) {
            if (push)
                w->metrics.produced++;
            else
                w->metrics.consumed++;
            log_event(w->name, push ? "üretti" : "tüketti", b->name, value);
            pthread_cond_signal(push ? &b->not_empty : &b->not_full);
            break;
        }
        log_event(w->name, push ? "dolu, kilidi bırakıp bekliyor" :
                                  "boş, kilidi bırakıp bekliyor", b->name, NULL);
        uint64_t start = now_us();
        rc = pthread_cond_wait(push ? &b->not_full : &b->not_empty, &b->mutex);
        record_wait(w, start);
        if (rc) {
            w->error = rc;
            break;
        }
        log_event(w->name, "kilidi tekrar aldı", b->name, NULL);
    }
    pthread_mutex_unlock(&b->mutex);
    log_event(w->name, "kilidi bıraktı", b->name, NULL);
    return done;
}

/* Her üretici kendi sıra numarasını üretir. Dolu tamponda beklerken aynı
 * değer korunur. İşaretli tamsayı taşmasını önlemek için başa dönülür. */
void *producer_thread(void *arg)
{
    WorkerArgs *w = arg;
    if (!w || !w->name || !w->out_buffer || !w->out_buffer->try_push) {
        if (w)
            w->error = EINVAL;
        return NULL;
    }
    int value = 1;
    while (worker_delay(w, w->out_buffer) &&
           worker_transfer(w, w->out_buffer, &value, true))
        value = value == INT_MAX ? 1 : value + 1;
    return NULL;
}

/* Son tüketicinin işlemini bitirdiği öğe verime bir kez girer. Ara düğüm
 * aktarımları ayrı görünür. Genel ortalama, toplam bloke süresinin toplam
 * bekleme sayısına bölümüdür. Aynı anda bekleyenlerin süreleri toplanır. */
void worker_summary(const WorkerArgs *workers, size_t count,
                    double elapsed_seconds, uint64_t deadlocks)
{
    uint64_t completed = 0, blocked = 0, waits = 0;
    pthread_mutex_lock(&log_mutex);
    puts("İş parçacığı | Üretim | Tüketim | Tamamlanan | Bekleme | Bloke (us) | Ort. (us) | Hata");
    for (size_t i = 0; i < count; i++) {
        const WorkerMetrics *m = &workers[i].metrics;
        printf("%s | %" PRIu64 " | %" PRIu64 " | %" PRIu64 " | %" PRIu64
               " | %" PRIu64 " | %.2f | %d\n", workers[i].name, m->produced,
               m->consumed, m->completed, m->waits, m->blocked_us,
               m->waits ? (double)m->blocked_us / m->waits : 0, workers[i].error);
        completed += m->completed;
        blocked += m->blocked_us;
        waits += m->waits;
    }
    printf("Verim: %.2f öğe/sn | Ortalama bekleme: %.2f us | Toplam bloke: %" PRIu64
           " us | Deadlock: %" PRIu64 " (%.4f olay/sn)\n",
           elapsed_seconds > 0 ? completed / elapsed_seconds : 0,
           waits ? (double)blocked / waits : 0, blocked, deadlocks,
           elapsed_seconds > 0 ? deadlocks / elapsed_seconds : 0);
    pthread_mutex_unlock(&log_mutex);
}
