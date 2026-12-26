#include "consumer.h"
#include "producer.h"

/*
 * Tüketici iş parçacığının ana çalışma döngüsüdür.
 *
 * Normal tüketici giriş tamponundan aldığı öğeyi
 * işleyerek veri akışını sonlandırır.
 *
 * Hibrit tüketici ise aldığı öğeyi işledikten
 * sonra başka bir tampona aktarır.
 *
 * Örnek: B>C3>A
 */
void *consumer_thread(void *arg)
{
    const ThreadArg *a = arg;

    if (!a || !a->ctx || !a->tcfg)
        return NULL;

    SimContext *ctx = a->ctx;
    const ThreadConfig *t = a->tcfg;

    bool hybrid = t->type == THREAD_HYBRID;

    /* Geçersiz tampon indekslerine erişimi önle. */
    if ((!hybrid && t->type != THREAD_CONSUMER) ||
        t->in_buf < 0 ||
        t->in_buf >= MAX_BUFFERS ||
        (hybrid && (t->out_buf < 0 ||
                    t->out_buf >= MAX_BUFFERS))) {

        log_event(ctx,
                  "%s: Geçersiz tüketici bağlantısı.",
                  t->name);

        return NULL;
    }

    WorkerStats stats = {0};

    Buffer *in = &ctx->buffers[t->in_buf];

    while (ctx->running) {
        int item;
        uint64_t wait = 0, blocked = 0;

        /*
         * Tampon boşsa buffer_pop bekler.
         * Başarılı işlemde öğe kuyruktan silinir.
         * Fonksiyon döndüğünde giriş kilidi bırakılmıştır.
         */
        int result = buffer_pop(ctx, in, &item,
                                t->index, &wait, &blocked);

        stats.attempts++;
        stats.wait_us += wait;
        stats.block_us += blocked;

        if (result != 0)
            break;

        log_event(ctx,
                  "%s: %c tamponundan %d aldı.",
                  t->name, in->name, item);

        /*
         * Hesaplama süresini simüle eder.
         * Bu sırada herhangi bir tampon kilidi tutulmaz.
         */
        if (!worker_delay(a))
            break;

        if (hybrid) {
            /*
             * İşlenen öğeyi çıkış tamponuna aktar.
             * Çıkış tamponu doluysa yeni öğe almadan
             * önce mevcut aktarımın bitmesini bekle.
             */
            if (!worker_push(a, &stats, item))
                break;

        } else {
            /*
             * Sadece son tüketicinin tamamladığı
             * öğeler tüketim verimine dahil edilir.
             */
            stats.consumed++;

            log_event(ctx,
                      "%s: %d öğesini tüketti.",
                      t->name, item);
        }
    }

    /* Yerel performans sayaçlarını ortak yapıya aktar. */
    worker_finish(a, &stats);

    return NULL;
}
