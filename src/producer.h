#ifndef GROUP24_PRODUCER_H
#define GROUP24_PRODUCER_H

#include "common/utils.h"

/*
 * Her iş parçacığı kendi yerel sayaçlarını tutar.
 * Böylece her tampon işleminde metrik kilidi alınmaz.
 */
typedef struct {
    uint64_t produced;
    uint64_t consumed;
    uint64_t forwarded;
    uint64_t attempts;
    uint64_t wait_us;
    uint64_t block_us;
} WorkerStats;

/* Üretici iş parçacığının başlangıç fonksiyonu. */
void *producer_thread(void *arg);

/* Üretici ve tüketicilerin ortak yardımcı fonksiyonları. */
bool worker_delay(const ThreadArg *arg);

bool worker_push(const ThreadArg *arg,
                 WorkerStats *stats, int item);

void worker_finish(const ThreadArg *arg,
                   const WorkerStats *stats);

#endif
