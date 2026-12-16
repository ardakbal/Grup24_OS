#ifndef GROUP24_PRODUCER_H
#define GROUP24_PRODUCER_H

#include <pthread.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>

/* Her gerçek tampon için tek bir ortak bağlantı oluşturulur. queue, utils
 * modülünün dairesel kuyruğudur. try_push ve try_pop kilit zaten alınmışken
 * çalışır, kendi içlerinde beklemez. Dolu/boş ise false, başarıda true döner.
 * Bu sayede ortak modülün kuyruk düzenine veya alan adlarına bağımlı değiliz. */
typedef struct {
    const char *name;
    void *queue;
    bool (*try_push)(void *queue, int value);
    bool (*try_pop)(void *queue, int *value);
    pthread_mutex_t mutex;
    pthread_cond_t not_empty, not_full;
    atomic_bool closed;
} WorkerBuffer;

/* Otomatik veya statik ömürlü tamponun ilk tanımında kullanılır. */
#define WORKER_BUFFER(label, data, push_fn, pop_fn) { \
    .name = (label), .queue = (data), .try_push = (push_fn), .try_pop = (pop_fn), \
    .mutex = PTHREAD_MUTEX_INITIALIZER, .not_empty = PTHREAD_COND_INITIALIZER, \
    .not_full = PTHREAD_COND_INITIALIZER, .closed = false }

/* Sayaçları yalnızca ilgili iş parçacığı yazar. Ana program, her deneyde
 * sıfırdan başlatır ve bütün pthread_join çağrılarından sonra okur. */
typedef struct {
    uint64_t produced, consumed, completed;
    uint64_t waits, blocked_us;
} WorkerMetrics;

typedef struct {
    const char *name;
    unsigned delay_ms;
    WorkerBuffer *in_buffer, *out_buffer;
    WorkerMetrics metrics;
    int error; /* Başarıda 0, aksi halde errno veya pthread hata numarası. */
} WorkerArgs;

void *producer_thread(void *arg);
/* Süre dolunca önce TÜM tamponları kapat, sonra join yap ve en son yok et. */
void worker_buffer_close(WorkerBuffer *buffer);
void worker_buffer_destroy(WorkerBuffer *buffer);
void worker_log_deadlock(const char *chain);
void worker_summary(const WorkerArgs *workers, size_t count,
                    double elapsed_seconds, uint64_t deadlocks);

/* İki iş parçacığı türünün ortak yardımcıları. false, kapanma ya da hata
 * bildirir. Hatalar WorkerArgs.error üzerinden ana programa iletilir. */
bool worker_delay(WorkerArgs *worker, WorkerBuffer *buffer);
bool worker_transfer(WorkerArgs *worker, WorkerBuffer *buffer, int *value, bool push);

#endif
