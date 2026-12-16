#include "consumer.h"

#include <errno.h>

/* Öğe önce giriş kuyruğundan silinir. Hesaplama süresince yalnız yerel
 * kopya tutulur. B>C3>A bağlantısında B kilidi, A kilidi istenmeden önce
 * bırakılır. Normal akışta iki kilit birbirini beklemez. */
void *consumer_thread(void *arg)
{
    WorkerArgs *w = arg;
    if (!w || !w->name || !w->in_buffer || !w->in_buffer->try_pop ||
        (w->out_buffer && !w->out_buffer->try_push)) {
        if (w)
            w->error = EINVAL;
        return NULL;
    }

    int value;
    while (worker_transfer(w, w->in_buffer, &value, false)) {
        if (!worker_delay(w, w->in_buffer))
            break;

        /* İşlem süresi uyku ile temsil edilir. Değer değişmeden iletilir.
         * Çıkış doluysa yeni öğe almadan önce bu aktarımı tamamlarız. */
        if (w->out_buffer) {
            if (!worker_transfer(w, w->out_buffer, &value, true))
                break;
        } else {
            w->metrics.completed++;
        }
    }
    return NULL;
}
