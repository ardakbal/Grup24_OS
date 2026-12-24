/**
 * @file main.c
 * @brief Grup 24 - Çoklu İş Parçacıklı Üretici-Tüketici ve Kilitlenme Analiz Sistemi
 *        Ana program akışı: yapılandırma yükleme, iş parçacığı yönetimi ve temiz kapanış.
 */

#define _POSIX_C_SOURCE 200809L

#include "common/utils.h"
#include "consumer.h"
#include "deadlock.h"
#include "producer.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/**
 * @brief Programın kullanım bilgisini yazdırır.
 */
static void print_usage(const char *prog_name) {
    fprintf(stderr, "Kullanım: %s <yapilandirma_dosyasi.cfg>\n", prog_name);
    fprintf(stderr, "Örnek   : %s configs/deney1_dusuk_yuk.cfg\n", prog_name);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    const char *cfg_path = argv[1];
    SimContext ctx;
    memset(&ctx, 0, sizeof(SimContext));

    /* 1. Yapılandırma dosyasını ayrıştır */
    if (config_parse(cfg_path, &ctx.config) != 0) {
        fprintf(stderr, "[HATA] Yapılandırma yüklenemedi: %s\n", cfg_path);
        return EXIT_FAILURE;
    }

    /* 2. Loglama, metrik ve kaynak izleme yapılarını başlat */
    pthread_mutex_init(&ctx.log_mutex, NULL);
    metrics_init(&ctx.metrics);
    tracker_init(&ctx.tracker);
    atomic_init(&ctx.running, true);

    /* 3. Tanımlı tamponları (A ve B) başlat */
    const char buf_names[MAX_BUFFERS] = {'A', 'B'};
    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (ctx.config.buf_size[i] > 0) {
            if (buffer_init(&ctx.buffers[i], i, buf_names[i], ctx.config.buf_size[i]) != 0) {
                fprintf(stderr, "[HATA] %c tamponu başlatılamadı.\n", buf_names[i]);
                for (int j = 0; j < i; j++) {
                    buffer_destroy(&ctx.buffers[j]);
                }
                tracker_destroy(&ctx.tracker);
                metrics_destroy(&ctx.metrics);
                pthread_mutex_destroy(&ctx.log_mutex);
                return EXIT_FAILURE;
            }
        }
    }

    ctx.metrics.start_time_us = get_time_us();
    log_event(&ctx, "Simülasyon başlatıldı (dosya: %s, süre: %d sn, iş parçacığı: %d).",
              cfg_path, ctx.config.duration_sec, ctx.config.thread_count);

    /* 4. Kilitlenme (Deadlock) izleyici iş parçacığını başlat */
    pthread_t monitor_tid;
    int monitor_started = (pthread_create(&monitor_tid, NULL, deadlock_monitor_thread, &ctx) == 0);
    if (!monitor_started) {
        fprintf(stderr, "[UYARI] Deadlock izleyici iş parçacığı başlatılamadı.\n");
    }

    /* 5. Üretici ve tüketici (hibrit dahil) iş parçacıklarını başlat */
    pthread_t worker_tids[MAX_THREADS];
    ThreadArg worker_args[MAX_THREADS];
    int created_count = 0;

    for (int i = 0; i < ctx.config.thread_count; i++) {
        worker_args[i].ctx  = &ctx;
        worker_args[i].tcfg = &ctx.config.threads[i];

        void *(*entry_fn)(void *) = (ctx.config.threads[i].type == THREAD_PRODUCER)
                                        ? producer_thread
                                        : consumer_thread;

        if (pthread_create(&worker_tids[i], NULL, entry_fn, &worker_args[i]) != 0) {
            fprintf(stderr, "[HATA] %s iş parçacığı oluşturulamadı.\n",
                    ctx.config.threads[i].name);
            atomic_store(&ctx.running, false);
            break;
        }
        created_count++;
    }

    /* 6. Belirlenen süre (t saniye) boyunca simülasyonu çalıştır */
    if (atomic_load(&ctx.running)) {
        sleep((unsigned int)ctx.config.duration_sec);
    }

    /* 7. Güvenli sonlandırma: bayrağı indir ve bekleyen iş parçacıklarını uyandır */
    log_event(&ctx, "Süre doldu, iş parçacıkları güvenli biçimde sonlandırılıyor...");
    atomic_store(&ctx.running, false);

    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (ctx.config.buf_size[i] > 0) {
            buffer_broadcast_all(&ctx.buffers[i]);
        }
    }

    /* 8. Tüm iş parçacıklarının bitmesini bekle */
    for (int i = 0; i < created_count; i++) {
        pthread_join(worker_tids[i], NULL);
    }
    if (monitor_started) {
        pthread_join(monitor_tid, NULL);
    }

    /* 9. Bitiş zamanını kaydet ve performans özetini yazdır */
    ctx.metrics.end_time_us = get_time_us();
    metrics_print_summary(&ctx);

    /* 10. Tüm bellek ve senkronizasyon kaynaklarını temizle */
    for (int i = 0; i < MAX_BUFFERS; i++) {
        if (ctx.config.buf_size[i] > 0) {
            buffer_destroy(&ctx.buffers[i]);
        }
    }
    tracker_destroy(&ctx.tracker);
    metrics_destroy(&ctx.metrics);
    pthread_mutex_destroy(&ctx.log_mutex);

    return EXIT_SUCCESS;
}
