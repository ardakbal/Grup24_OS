#define _POSIX_C_SOURCE 200809L

#include "producer.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <time.h>

/*
 * Yapılandırma dosyasında belirtilen milisaniye
 * cinsinden çalışma aralığını simüle eder.
 *
 * Uzun beklemeler küçük parçalara ayrılarak
 * simülasyonun sonlandırılması kontrol edilir.
 * Bekleme sırasında tampon kilidi tutulmaz.
 */
bool worker_delay(const ThreadArg *arg)
{
    int remaining = arg->tcfg->interval_ms;

    while (remaining > 0 && arg->ctx->running) {
        int ms = remaining > 50 ? 50 : remaining;

        struct timespec delay = {
            .tv_sec = 0,
            .tv_nsec = ms * 1000000L
        };

        while (nanosleep(&delay, &delay) != 0) {
            if (errno != EINTR) {
                log_event(arg->ctx,
                          "%s: Bekleme hatası.",
                          arg->tcfg->name);
                return false;
            }

            if (!arg->ctx->running)
                return false;
        }

        remaining -= ms;
    }

    return arg->ctx->running != 0;
}

/*
 * Üretilen veya işlenen öğeyi hedef tampona ekler.
 *
 * Tampon kilitleme ve dolu tamponda bekleme
 * işlemleri ortak buffer_push fonksiyonundadır.
 * Bu nedenle burada ikinci bir kilit alınmaz.
 */
bool worker_push(const ThreadArg *arg,
                 WorkerStats *stats, int item)
{
    SimContext *ctx = arg->ctx;
    const ThreadConfig *t = arg->tcfg;

    Buffer *out = &ctx->buffers[t->out_buf];

    uint64_t wait = 0;

    int result = buffer_push(ctx, out, item,
                             t->index, &wait);

    stats->attempts++;
    stats->wait_us += wait;

    if (result != 0)
        return false;

    /*
     * Ara düğümlerin aktardığı öğeler yeni üretim
     * olarak sayılmaz. Böylece aynı öğenin tekrar
     * sayılması engellenir.
     */
    if (t->type == THREAD_HYBRID) {
        stats->forwarded++;

        log_event(ctx,
                  "%s: %c tamponuna %d aktardı.",
                  t->name, out->name, item);
    } else {
        stats->produced++;

        log_event(ctx,
                  "%s: %c tamponuna %d üretti.",
                  t->name, out->name, item);
    }

    return true;
}

/*
 * İş parçacığı sonlandığında yerel sayaçlarını
 * ortak performans sayaçlarına aktarır.
 *
 * Birden fazla iş parçacığı aynı anda sonlanabileceği
 * için ortak sayaçlar mutex ile korunur.
 */
void worker_finish(const ThreadArg *arg,
                   const WorkerStats *stats)
{
    Metrics *m = &arg->ctx->metrics;

    pthread_mutex_lock(&m->mutex);

    m->produced_count += stats->produced;
    m->consumed_count += stats->consumed;
    m->total_wait_us += stats->wait_us;
    m->wait_events += stats->attempts;

    /*
     * Ortak tampon fonksiyonları gerçek bloke süresini
     * ayrı vermediğinden bekleme süresi tahmin olarak
     * kullanılır.
     */
    m->total_block_us += stats->wait_us;

    pthread_mutex_unlock(&m->mutex);

    log_event(arg->ctx,
              "%s: Üretim=%" PRIu64
              ", Tüketim=%" PRIu64
              ", Aktarım=%" PRIu64
              ", Bekleme=%" PRIu64 " us",
              arg->tcfg->name,
              stats->produced,
              stats->consumed,
              stats->forwarded,
              stats->wait_us);
}

/*
 * Üretici iş parçacığının ana çalışma döngüsüdür.
 * Her üretici kendi sıra numarasını üretir.
 * Simülasyon sona erene kadar hedef tampona
 * belirlenen aralıklarla tamsayı ekler.
 */
void *producer_thread(void *arg)
{
    const ThreadArg *a = arg;

    if (!a || !a->ctx || !a->tcfg)
        return NULL;

    const ThreadConfig *t = a->tcfg;

    if (t->type != THREAD_PRODUCER ||
        t->out_buf < 0 ||
        t->out_buf >= MAX_BUFFERS) {
        log_event(a->ctx,
                  "%s: Geçersiz üretici bağlantısı.",
                  t->name);
        return NULL;
    }

    WorkerStats stats = {0};
    int item = 1;

    while (a->ctx->running) {
        if (!worker_delay(a))
            break;

        if (!worker_push(a, &stats, item))
            break;

        /* Tamsayı taşmasını önle. */
        item = item == INT_MAX ? 1 : item + 1;
    }

    worker_finish(a, &stats);

    return NULL;
}
