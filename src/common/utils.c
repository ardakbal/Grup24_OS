/**
 * @file utils.c
 * @brief Grup 24 - Yapılandırma ayrıştırıcı, sınırlı tampon (bounded buffer),
 *        senkronizasyon, zamanlama, loglama, metrik ve kaynak izleme uygulaması.
 */

#define _POSIX_C_SOURCE 200809L

#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* =========================================================================
 * Yardımcı Statik Fonksiyonlar (Ayrıştırıcı İçin)
 * ========================================================================= */

/**
 * @brief Satırdaki '//' yorumunu keser ve baş/son boşlukları temizler.
 */
static char *trim_and_strip_comment(char *line) {
    char *comment = strstr(line, "//");
    if (comment != NULL) {
        *comment = '\0';
    }

    while (*line && isspace((unsigned char)*line)) {
        line++;
    }

    size_t len = strlen(line);
    while (len > 0 && isspace((unsigned char)line[len - 1])) {
        line[--len] = '\0';
    }

    return line;
}

/**
 * @brief Tampon karakterini ('A'/'B') ilgili indekse çevirir.
 */
static int char_to_buf_id(char c) {
    if (c == 'A' || c == 'a') return BUF_A;
    if (c == 'B' || c == 'b') return BUF_B;
    return BUF_NONE;
}

/**
 * @brief İş parçacığı adına göre SimConfig içinde indeks arar; yoksa ekler.
 */
static int find_or_add_thread(SimConfig *cfg, const char *name) {
    for (int i = 0; i < cfg->thread_count; i++) {
        if (strcmp(cfg->threads[i].name, name) == 0) {
            return i;
        }
    }

    if (cfg->thread_count >= MAX_THREADS) {
        fprintf(stderr, "[HATA] Maksimum iş parçacığı sayısı (%d) aşıldı.\n", MAX_THREADS);
        return -1;
    }

    int idx = cfg->thread_count++;
    ThreadConfig *t = &cfg->threads[idx];
    memset(t, 0, sizeof(ThreadConfig));
    t->index = idx;
    snprintf(t->name, sizeof(t->name), "%s", name);
    t->in_buf = BUF_NONE;
    t->out_buf = BUF_NONE;
    t->interval_ms = 10; /* Varsayılan bekleme süresi */
    t->reverse_lock = false;
    return idx;
}

/* =========================================================================
 * Yapılandırma Ayrıştırıcısı (Configuration Parser)
 * ========================================================================= */

int config_parse(const char *filepath, SimConfig *cfg) {
    if (filepath == NULL || cfg == NULL) {
        return -1;
    }

    memset(cfg, 0, sizeof(SimConfig));
    cfg->duration_sec = 20; /* Varsayılan çalışma süresi */

    FILE *fp = fopen(filepath, "r");
    if (fp == NULL) {
        perror("[HATA] Yapılandırma dosyası açılamadı");
        return -1;
    }

    char raw_line[256];
    int line_no = 0;

    while (fgets(raw_line, sizeof(raw_line), fp) != NULL) {
        line_no++;
        char *line = trim_and_strip_comment(raw_line);
        if (*line == '\0') {
            continue;
        }

        /* 1) Tampon boyutu tanımı: A[22] veya B[12] */
        if ((line[0] == 'A' || line[0] == 'B') && line[1] == '[') {
            int size = 0;
            char close_bracket = '\0';
            if (sscanf(line + 2, "%d%c", &size, &close_bracket) == 2 &&
                close_bracket == ']' && size > 0) {
                cfg->buf_size[char_to_buf_id(line[0])] = size;
                continue;
            }
            fprintf(stderr, "[HATA] Satır %d: Geçersiz tampon tanımı: %s\n", line_no, line);
            fclose(fp);
            return -1;
        }

        /* 2) Çalışma süresi tanımı: t:60 */
        if (line[0] == 't' && line[1] == ':') {
            int sec = atoi(line + 2);
            if (sec <= 0) {
                fprintf(stderr, "[HATA] Satır %d: Geçersiz çalışma süresi: %s\n", line_no, line);
                fclose(fp);
                return -1;
            }
            cfg->duration_sec = sec;
            continue;
        }

        /* 3) Opsiyonel yapay deadlock modu: deadlock:1 */
        if (strncmp(line, "deadlock:", 9) == 0) {
            cfg->deadlock_mode = (atoi(line + 9) != 0);
            continue;
        }

        /* 4) Veri akışı tanımı: P1>A, A>C1 veya B>C3>A */
        if (strchr(line, '>') != NULL) {
            char copy[256];
            snprintf(copy, sizeof(copy), "%s", line);

            char *tok1 = strtok(copy, ">");
            char *tok2 = strtok(NULL, ">");
            char *tok3 = strtok(NULL, ">");

            if (tok1 == NULL || tok2 == NULL) {
                fprintf(stderr, "[HATA] Satır %d: Geçersiz bağlantı tanımı: %s\n", line_no, line);
                fclose(fp);
                return -1;
            }

            tok1 = trim_and_strip_comment(tok1);
            tok2 = trim_and_strip_comment(tok2);
            if (tok3 != NULL) {
                tok3 = trim_and_strip_comment(tok3);
            }

            if (tok3 != NULL) {
                /* Hibrit düğüm: B>C3>A */
                int in_id  = char_to_buf_id(tok1[0]);
                int out_id = char_to_buf_id(tok3[0]);
                int idx    = find_or_add_thread(cfg, tok2);
                if (idx < 0 || in_id == BUF_NONE || out_id == BUF_NONE) {
                    fprintf(stderr, "[HATA] Satır %d: Geçersiz hibrit düğüm: %s\n", line_no, line);
                    fclose(fp);
                    return -1;
                }
                cfg->threads[idx].type    = THREAD_HYBRID;
                cfg->threads[idx].in_buf  = in_id;
                cfg->threads[idx].out_buf = out_id;
            } else if (strlen(tok1) == 1 && char_to_buf_id(tok1[0]) != BUF_NONE) {
                /* Tüketici: A>C1 */
                int in_id = char_to_buf_id(tok1[0]);
                int idx   = find_or_add_thread(cfg, tok2);
                if (idx < 0) {
                    fclose(fp);
                    return -1;
                }
                cfg->threads[idx].type    = THREAD_CONSUMER;
                cfg->threads[idx].in_buf  = in_id;
                cfg->threads[idx].out_buf = BUF_NONE;
            } else if (strlen(tok2) == 1 && char_to_buf_id(tok2[0]) != BUF_NONE) {
                /* Üretici: P1>A */
                int out_id = char_to_buf_id(tok2[0]);
                int idx    = find_or_add_thread(cfg, tok1);
                if (idx < 0) {
                    fclose(fp);
                    return -1;
                }
                cfg->threads[idx].type    = THREAD_PRODUCER;
                cfg->threads[idx].in_buf  = BUF_NONE;
                cfg->threads[idx].out_buf = out_id;
            } else {
                fprintf(stderr, "[HATA] Satır %d: Bilinmeyen akış biçimi: %s\n", line_no, line);
                fclose(fp);
                return -1;
            }
            continue;
        }

        /* 5) Zamanlama tanımı: P1:10 veya C1:10 */
        char *colon = strchr(line, ':');
        if (colon != NULL) {
            *colon = '\0';
            char *tname = trim_and_strip_comment(line);
            int ms = atoi(colon + 1);
            if (ms <= 0) {
                fprintf(stderr, "[HATA] Satır %d: Geçersiz süre değeri (%s).\n", line_no, tname);
                fclose(fp);
                return -1;
            }
            int idx = find_or_add_thread(cfg, tname);
            if (idx < 0) {
                fclose(fp);
                return -1;
            }
            cfg->threads[idx].interval_ms = ms;
            continue;
        }

        fprintf(stderr, "[UYARI] Satır %d tanınmadı ve atlandı: %s\n", line_no, line);
    }

    fclose(fp);

    /* Zorunlu doğrulamalar */
    if (cfg->thread_count < MIN_THREADS) {
        fprintf(stderr, "[HATA] En az %d iş parçacığı tanımlanmalıdır (bulunan: %d).\n",
                MIN_THREADS, cfg->thread_count);
        return -1;
    }

    for (int i = 0; i < cfg->thread_count; i++) {
        ThreadConfig *t = &cfg->threads[i];
        if (t->in_buf != BUF_NONE && cfg->buf_size[t->in_buf] <= 0) {
            fprintf(stderr, "[HATA] %s için girdi tamponu boyutu tanımlı değil.\n", t->name);
            return -1;
        }
        if (t->out_buf != BUF_NONE && cfg->buf_size[t->out_buf] <= 0) {
            fprintf(stderr, "[HATA] %s için çıktı tamponu boyutu tanımlı değil.\n", t->name);
            return -1;
        }
    }

    return 0;
}

/* =========================================================================
 * Sınırlı Tampon (Bounded Buffer) ve Senkronizasyon
 * ========================================================================= */

int buffer_init(Buffer *buf, int id, char name, int capacity) {
    if (buf == NULL || capacity <= 0) {
        return -1;
    }

    memset(buf, 0, sizeof(Buffer));
    buf->id = id;
    buf->name = name;
    buf->capacity = capacity;
    buf->data = (int *)calloc((size_t)capacity, sizeof(int));
    if (buf->data == NULL) {
        perror("[HATA] Tampon belleği ayrılamadı");
        return -1;
    }

    if (pthread_mutex_init(&buf->mutex, NULL) != 0 ||
        pthread_cond_init(&buf->not_full, NULL) != 0 ||
        pthread_cond_init(&buf->not_empty, NULL) != 0) {
        free(buf->data);
        buf->data = NULL;
        return -1;
    }

    return 0;
}

void buffer_destroy(Buffer *buf) {
    if (buf == NULL || buf->data == NULL) {
        return;
    }
    pthread_cond_destroy(&buf->not_empty);
    pthread_cond_destroy(&buf->not_full);
    pthread_mutex_destroy(&buf->mutex);
    free(buf->data);
    buf->data = NULL;
    buf->capacity = 0;
}

void buffer_broadcast_all(Buffer *buf) {
    if (buf == NULL || buf->data == NULL) {
        return;
    }
    pthread_mutex_lock(&buf->mutex);
    pthread_cond_broadcast(&buf->not_full);
    pthread_cond_broadcast(&buf->not_empty);
    pthread_mutex_unlock(&buf->mutex);
}

int buffer_push(SimContext *ctx, Buffer *buf, int item, int thread_idx, uint64_t *wait_us_out, uint64_t *block_us_out) {
    if (ctx == NULL || buf == NULL || buf->data == NULL) {
        return -1;
    }

    const char *tname = ctx->config.threads[thread_idx].name;


    /* Kilit bekleme durumunu deadlock izleyiciye bildir */
    tracker_set_waiting(&ctx->tracker, thread_idx, buf->id);
    /* İlk denemede alınan kilidin maliyeti bloke süresine girmez. */
    uint64_t start = get_time_us();
    int rc = pthread_mutex_trylock(&buf->mutex);
    if (rc == EBUSY) {
        if (pthread_mutex_lock(&buf->mutex) != 0) return -1;
    } else if (rc != 0) {
        return -1;
    }
    uint64_t waited = get_time_us() - start;
    uint64_t blocked = rc == EBUSY ? waited : 0;
    tracker_set_holder(&ctx->tracker, buf->id, thread_idx);
    log_event(ctx, "İş parçacığı %s, %c tampon kilidini aldı.", tname, buf->name);

    /* Tampon doluysa yer açılana veya simülasyon durana kadar bekle */
    while (buf->count == buf->capacity && ctx->running) {
        tracker_release_holder(&ctx->tracker, buf->id, thread_idx);
        tracker_set_waiting(&ctx->tracker, thread_idx, buf->id);
        start = get_time_us();
        pthread_cond_wait(&buf->not_full, &buf->mutex);
        uint64_t elapsed = get_time_us() - start;
        waited += elapsed;
        blocked += elapsed;
        tracker_set_holder(&ctx->tracker, buf->id, thread_idx);
    }

    if (block_us_out) *block_us_out = blocked;
    if (wait_us_out != NULL) {
        *wait_us_out = waited;
    }

    if (!ctx->running) {
        tracker_release_holder(&ctx->tracker, buf->id, thread_idx);
        log_event(ctx, "İş parçacığı %s, %c tampon kilidini bıraktı (sonlandırma).", tname, buf->name);
        pthread_mutex_unlock(&buf->mutex);
        return -1;
    }

    /* Dairesel kuyruğa öğeyi ekle */
    buf->data[buf->tail] = item;
    buf->tail = (buf->tail + 1) % buf->capacity;
    buf->count++;

    /* Bekleyen tüketicilerden birini uyandır */
    pthread_cond_signal(&buf->not_empty);

    tracker_release_holder(&ctx->tracker, buf->id, thread_idx);
    log_event(ctx, "İş parçacığı %s, %c tampon kilidini bıraktı (doluluk: %d/%d).",
              tname, buf->name, buf->count, buf->capacity);
    pthread_mutex_unlock(&buf->mutex);
    return 0;
}

int buffer_pop(SimContext *ctx, Buffer *buf, int *item_out, int thread_idx, uint64_t *wait_us_out, uint64_t *block_us_out) {
    if (ctx == NULL || buf == NULL || buf->data == NULL || item_out == NULL) {
        return -1;
    }

    const char *tname = ctx->config.threads[thread_idx].name;


    /* Kilit bekleme durumunu deadlock izleyiciye bildir */
    tracker_set_waiting(&ctx->tracker, thread_idx, buf->id);
    /* İlk denemede alınan kilidin maliyeti bloke süresine girmez. */
    uint64_t start = get_time_us();
    int rc = pthread_mutex_trylock(&buf->mutex);
    if (rc == EBUSY) {
        if (pthread_mutex_lock(&buf->mutex) != 0) return -1;
    } else if (rc != 0) {
        return -1;
    }
    uint64_t waited = get_time_us() - start;
    uint64_t blocked = rc == EBUSY ? waited : 0;
    tracker_set_holder(&ctx->tracker, buf->id, thread_idx);
    log_event(ctx, "İş parçacığı %s, %c tampon kilidini aldı.", tname, buf->name);

    /* Tampon boşsa öğe gelene veya simülasyon durana kadar bekle */
    while (buf->count == 0 && ctx->running) {
        tracker_release_holder(&ctx->tracker, buf->id, thread_idx);
        tracker_set_waiting(&ctx->tracker, thread_idx, buf->id);
        start = get_time_us();
        pthread_cond_wait(&buf->not_empty, &buf->mutex);
        uint64_t elapsed = get_time_us() - start;
        waited += elapsed;
        blocked += elapsed;
        tracker_set_holder(&ctx->tracker, buf->id, thread_idx);
    }

    if (block_us_out) *block_us_out = blocked;
    if (wait_us_out != NULL) {
        *wait_us_out = waited;
    }

    if (!ctx->running) {
        tracker_release_holder(&ctx->tracker, buf->id, thread_idx);
        log_event(ctx, "İş parçacığı %s, %c tampon kilidini bıraktı (sonlandırma).", tname, buf->name);
        pthread_mutex_unlock(&buf->mutex);
        return -1;
    }

    /* Dairesel kuyruktan öğeyi çıkar */
    *item_out = buf->data[buf->head];
    buf->head = (buf->head + 1) % buf->capacity;
    buf->count--;

    /* Bekleyen üreticilerden birini uyandır */
    pthread_cond_signal(&buf->not_full);

    tracker_release_holder(&ctx->tracker, buf->id, thread_idx);
    log_event(ctx, "İş parçacığı %s, %c tampon kilidini bıraktı (doluluk: %d/%d).",
              tname, buf->name, buf->count, buf->capacity);
    pthread_mutex_unlock(&buf->mutex);
    return 0;
}

/* =========================================================================
 * Zamanlama, Thread-Safe Loglama, Metrikler ve Kaynak İzleme
 * ========================================================================= */

uint64_t get_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

void log_event(SimContext *ctx, const char *fmt, ...) {
    if (ctx == NULL || fmt == NULL) {
        return;
    }

    double elapsed_sec = 0.0;
    if (ctx->metrics.start_time_us > 0) {
        elapsed_sec = (double)(get_time_us() - ctx->metrics.start_time_us) / 1000000.0;
    }

    pthread_mutex_lock(&ctx->log_mutex);
    printf("[%8.4fs] ", elapsed_sec);
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    printf("\n");
    fflush(stdout);
    pthread_mutex_unlock(&ctx->log_mutex);
}

void metrics_init(Metrics *m) {
    memset(m, 0, sizeof(Metrics));
    pthread_mutex_init(&m->mutex, NULL);
}

void metrics_destroy(Metrics *m) {
    pthread_mutex_destroy(&m->mutex);
}

void metrics_print_summary(SimContext *ctx) {
    Metrics *m = &ctx->metrics;
    double elapsed = (double)(m->end_time_us - m->start_time_us) / 1000000.0;
    if (elapsed <= 0.0) {
        elapsed = 1.0;
    }

    pthread_mutex_lock(&m->mutex);
    double prod_tp   = (double)m->produced_count / elapsed;
    double cons_tp   = (double)m->consumed_count / elapsed;
    double avg_wait  = (m->wait_events > 0)
                           ? ((double)m->total_wait_us / (double)m->wait_events) / 1000.0
                           : 0.0;
    double total_blk = (double)m->total_block_us / 1000.0;

    printf("\n============================================================\n");
    printf("                PERFORMANS ANALİZİ ÖZETİ                    \n");
    printf("============================================================\n");
    printf(" Toplam Çalışma Süresi       : %.2f sn\n", elapsed);
    printf(" Toplam Üretilen Öğe         : %llu\n", (unsigned long long)m->produced_count);
    printf(" Toplam Tüketilen Öğe        : %llu\n", (unsigned long long)m->consumed_count);
    printf(" Üretim Verimi (Throughput)  : %.2f öğe/sn\n", prod_tp);
    printf(" Tüketim Verimi (Throughput) : %.2f öğe/sn\n", cons_tp);
    printf(" Tampon Çağrısı Sayısı       : %llu\n", (unsigned long long)m->wait_events);
    printf(" Ortalama Bekleme Süresi     : %.3f ms\n", avg_wait);
    printf(" Toplam Bloke Olma Süresi    : %.3f ms\n", total_blk);
    printf(" Tespit Edilen Kilitlenme    : %llu\n", (unsigned long long)m->deadlock_count);
    printf("============================================================\n");
    pthread_mutex_unlock(&m->mutex);
}

void tracker_init(ResourceTracker *t) {
    pthread_mutex_init(&t->mutex, NULL);
    for (int i = 0; i < MAX_BUFFERS; i++) {
        t->holder[i] = -1;
    }
    for (int i = 0; i < MAX_THREADS; i++) {
        t->waiting_for[i] = -1;
    }
}

void tracker_destroy(ResourceTracker *t) {
    pthread_mutex_destroy(&t->mutex);
}

void tracker_set_waiting(ResourceTracker *t, int thread_idx, int buf_id) {
    pthread_mutex_lock(&t->mutex);
    if (thread_idx >= 0 && thread_idx < MAX_THREADS) {
        t->waiting_for[thread_idx] = buf_id;
    }
    pthread_mutex_unlock(&t->mutex);
}

void tracker_set_holder(ResourceTracker *t, int buf_id, int thread_idx) {
    pthread_mutex_lock(&t->mutex);
    if (buf_id >= 0 && buf_id < MAX_BUFFERS) {
        t->holder[buf_id] = thread_idx;
    }
    if (thread_idx >= 0 && thread_idx < MAX_THREADS) {
        t->waiting_for[thread_idx] = -1;
    }
    pthread_mutex_unlock(&t->mutex);
}

void tracker_release_holder(ResourceTracker *t, int buf_id, int thread_idx) {
    pthread_mutex_lock(&t->mutex);
    if (buf_id >= 0 && buf_id < MAX_BUFFERS && t->holder[buf_id] == thread_idx) {
        t->holder[buf_id] = -1;
    }
    pthread_mutex_unlock(&t->mutex);
}
