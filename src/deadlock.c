/**
 * @file deadlock.c
 * @brief Grup 24 - Kilitlenme (Deadlock) Tespit Modülü Uygulaması.
 *
 * ResourceTracker tablosundan periyodik olarak anlık görüntü alır ve üç temel
 * analizi gerçekleştirir:
 *   1. Döngüsel bekleme (Circular Wait): Bekleme Grafiği (Wait-For Graph - WFG)
 *      üzerinde 3-renkli DFS ile döngü (cycle) tespiti ve zincir loglaması.
 *   2. Bloke olmuş iş parçacıkları: Aynı kaynakta eşik süreyi aşan aralıksız
 *      beklemelerin tespiti ve uyarısı.
 *   3. Kaynak çekişmesi (Resource Contention): Aynı tampon için eşzamanlı
 *      bekleyen birden fazla iş parçacığının tespiti ve raporlanması.
 *
 * Ayrıca Deney 3 (deadlock:1) için zıt sırada kilit alan iki kontrollü test
 * iş parçacığı ile gerçek tampon kilitleri üzerinde yapay kilitlenme oluşturup
 * tespit sonrası güvenli kurtarma (recovery) uygular.
 */

#define _POSIX_C_SOURCE 200809L

#include "deadlock.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* İzleme, eşik ve yapay kilitlenme test sabitleri (milisaniye) */
#define DEADLOCK_CHECK_INTERVAL_MS      100
#define DEADLOCK_TEST_INITIAL_DELAY_MS  1000
#define DEADLOCK_TEST_PERIOD_MS         10000
#define DEADLOCK_TRYLOCK_SLEEP_MS       10

/* Bloke olmuş iş parçacığı ve kaynak çekişmesi eşikleri */
#define BLOCKED_THRESHOLD_MS            1000
#define BLOCKED_LOG_COOLDOWN_MS         2000
#define CONTENTION_MIN_WAITERS          2
#define CONTENTION_LOG_COOLDOWN_MS      2000

/* =========================================================================
 * Yardımcı Zamanlama Fonksiyonu
 * ========================================================================= */

/**
 * @brief Belirtilen milisaniye kadar kesintiye duyarlı biçimde uyur.
 */
static void sleep_ms_interruptible(const SimContext *ctx, int total_ms) {
    int remaining = total_ms;
    while (remaining > 0 && ctx->running) {
        int chunk = (remaining > 50) ? 50 : remaining;
        struct timespec ts = {
            .tv_sec  = chunk / 1000,
            .tv_nsec = (long)(chunk % 1000) * 1000000L
        };
        while (nanosleep(&ts, &ts) != 0) {
            if (errno != EINTR || !ctx->running) {
                return;
            }
        }
        remaining -= chunk;
    }
}

/* =========================================================================
 * Bekleme Grafiği (Wait-For Graph - WFG) Döngü Tespiti
 * ========================================================================= */

/**
 * @brief İş parçacığı indeksini okunabilir etikete çevirir.
 */
static const char *get_node_name(const SimContext *ctx, int idx, int dl_idx1, int dl_idx2) {
    if (idx >= 0 && idx < ctx->config.thread_count) {
        return ctx->config.threads[idx].name;
    }
    if (idx == dl_idx1) {
        return "DL1";
    }
    if (idx == dl_idx2) {
        return "DL2";
    }
    return "?";
}

/**
 * @brief Tampon indeksini karakter adına ('A'/'B') çevirir.
 */
static char get_buf_name(const SimContext *ctx, int buf_id) {
    if (buf_id >= 0 && buf_id < MAX_BUFFERS && ctx->buffers[buf_id].name != '\0') {
        return ctx->buffers[buf_id].name;
    }
    return (buf_id == BUF_A) ? 'A' : ((buf_id == BUF_B) ? 'B' : '?');
}

/**
 * @brief Anlık ResourceTracker görüntüsü üzerinde WFG döngüsü arar.
 *
 * Her iş parçacığı en fazla bir kaynak beklediği (waiting_for[u]) ve her
 * kaynağın en fazla bir sahibi olduğu (holder[r]) için grafikte her düğümün
 * çıkış derecesi en fazla 1'dir. 3-renkli DFS ile O(N) sürede döngü bulunur.
 *
 * @return Döngü bulunduysa true, aksi halde false.
 */
static bool detect_wfg_cycle(int total_nodes,
                             const int holder[MAX_BUFFERS],
                             const int waiting_for[MAX_THREADS],
                             int cycle_nodes[MAX_THREADS],
                             int cycle_res[MAX_THREADS],
                             int *cycle_len_out) {
    int state[MAX_THREADS];    /* 0: ziyaret edilmedi, 1: mevcut yolda, 2: tamamlandı */
    int path[MAX_THREADS];
    int path_pos[MAX_THREADS];

    memset(state, 0, sizeof(state));
    memset(path_pos, -1, sizeof(path_pos));

    for (int start = 0; start < total_nodes; start++) {
        if (state[start] != 0) {
            continue;
        }

        int path_len = 0;
        int cur = start;

        while (cur >= 0 && cur < total_nodes) {
            if (state[cur] == 2) {
                break;
            }
            if (state[cur] == 1) {
                /* Döngü bulundu: path_pos[cur] .. path_len - 1 */
                int c_start = path_pos[cur];
                int c_len = path_len - c_start;
                for (int k = 0; k < c_len; k++) {
                    int u = path[c_start + k];
                    cycle_nodes[k] = u;
                    cycle_res[k] = waiting_for[u];
                }
                *cycle_len_out = c_len;
                return true;
            }

            state[cur] = 1;
            path_pos[cur] = path_len;
            path[path_len++] = cur;

            int res = waiting_for[cur];
            if (res < 0 || res >= MAX_BUFFERS) {
                break;
            }

            int owner = holder[res];
            if (owner < 0 || owner >= total_nodes || owner == cur) {
                break;
            }

            cur = owner;
        }

        for (int k = 0; k < path_len; k++) {
            state[path[k]] = 2;
        }
    }

    *cycle_len_out = 0;
    return false;
}

/**
 * @brief Tespit edilen kilitlenme döngüsünü okunabilir zincir metnine dönüştürür.
 *        Örn: "DL1 --(B)--> DL2 --(A)--> DL1"
 */
static void format_cycle_chain(const SimContext *ctx,
                               const int cycle_nodes[MAX_THREADS],
                               const int cycle_res[MAX_THREADS],
                               int cycle_len,
                               int dl_idx1,
                               int dl_idx2,
                               char *out_buf,
                               size_t out_size) {
    size_t offset = 0;
    out_buf[0] = '\0';

    for (int i = 0; i < cycle_len; i++) {
        const char *name = get_node_name(ctx, cycle_nodes[i], dl_idx1, dl_idx2);
        char bname = get_buf_name(ctx, cycle_res[i]);
        int written = snprintf(out_buf + offset, out_size - offset,
                               "%s --(%c)--> ", name, bname);
        if (written < 0 || (size_t)written >= out_size - offset) {
            return;
        }
        offset += (size_t)written;
    }

    if (cycle_len > 0) {
        const char *first = get_node_name(ctx, cycle_nodes[0], dl_idx1, dl_idx2);
        snprintf(out_buf + offset, out_size - offset, "%s", first);
    }
}

/* =========================================================================
 * Bloke Olmuş İş Parçacıkları ve Kaynak Çekişmesi Analizi
 * ========================================================================= */

/**
 * @brief Eşik süreyi aşarak aynı kaynakta bloke kalan iş parçacıklarını tespit eder.
 */
static void check_blocked_threads(SimContext *ctx,
                                  int total_nodes,
                                  const int waiting_snap[MAX_THREADS],
                                  int dl_idx1,
                                  int dl_idx2,
                                  uint64_t now_us,
                                  int wait_res_prev[MAX_THREADS],
                                  uint64_t wait_since_us[MAX_THREADS],
                                  uint64_t last_block_log_us[MAX_THREADS],
                                  uint64_t *blocked_events_out) {
    for (int i = 0; i < total_nodes; i++) {
        int res = waiting_snap[i];
        if (res >= 0 && res < MAX_BUFFERS) {
            if (wait_res_prev[i] != res) {
                wait_res_prev[i] = res;
                wait_since_us[i] = now_us;
            } else {
                uint64_t dur_ms = (now_us - wait_since_us[i]) / 1000ULL;
                bool cooldown_ok = (last_block_log_us[i] == 0) ||
                                   ((now_us - last_block_log_us[i]) >=
                                    (uint64_t)BLOCKED_LOG_COOLDOWN_MS * 1000ULL);
                if (dur_ms >= BLOCKED_THRESHOLD_MS && cooldown_ok) {
                    (*blocked_events_out)++;
                    last_block_log_us[i] = now_us;
                    log_event(ctx,
                              "[BLOKE UYARISI] %s iş parçacığı %c tamponu için %" PRIu64
                              " ms'dir bloke durumda.",
                              get_node_name(ctx, i, dl_idx1, dl_idx2),
                              get_buf_name(ctx, res),
                              dur_ms);
                }
            }
        } else {
            wait_res_prev[i] = -1;
            wait_since_us[i] = 0;
        }
    }
}

/**
 * @brief Aynı tampon kaynağı üzerinde eşzamanlı bekleyen iş parçacığı yoğunluğunu
 *        (kaynak çekişmesi / resource contention) tespit eder.
 */
static void check_resource_contention(SimContext *ctx,
                                      int total_nodes,
                                      const int holder_snap[MAX_BUFFERS],
                                      const int waiting_snap[MAX_THREADS],
                                      int dl_idx1,
                                      int dl_idx2,
                                      uint64_t now_us,
                                      uint64_t last_contention_log_us[MAX_BUFFERS],
                                      int max_waiters[MAX_BUFFERS],
                                      uint64_t *contention_events_out) {
    for (int r = 0; r < MAX_BUFFERS; r++) {
        if (ctx->config.buf_size[r] <= 0) {
            continue;
        }

        int count = 0;
        char waiters_buf[256];
        size_t offset = 0;
        waiters_buf[0] = '\0';

        for (int i = 0; i < total_nodes; i++) {
            if (waiting_snap[i] == r) {
                count++;
                const char *name = get_node_name(ctx, i, dl_idx1, dl_idx2);
                int written = snprintf(waiters_buf + offset, sizeof(waiters_buf) - offset,
                                       "%s%s", (count > 1) ? ", " : "", name);
                if (written > 0 && (size_t)written < sizeof(waiters_buf) - offset) {
                    offset += (size_t)written;
                }
            }
        }

        if (count > max_waiters[r]) {
            max_waiters[r] = count;
        }

        if (count >= CONTENTION_MIN_WAITERS) {
            bool cooldown_ok = (last_contention_log_us[r] == 0) ||
                               ((now_us - last_contention_log_us[r]) >=
                                (uint64_t)CONTENTION_LOG_COOLDOWN_MS * 1000ULL);
            if (cooldown_ok) {
                (*contention_events_out)++;
                last_contention_log_us[r] = now_us;

                const char *owner_str = "yok/koşul beklemesinde";
                if (holder_snap[r] >= 0 && holder_snap[r] < total_nodes) {
                    owner_str = get_node_name(ctx, holder_snap[r], dl_idx1, dl_idx2);
                }

                log_event(ctx,
                          "[KAYNAK ÇEKİŞMESİ] %c tamponu için %d iş parçacığı eşzamanlı "
                          "bekliyor (sahip: %s, bekleyenler: %s).",
                          get_buf_name(ctx, r), count, owner_str, waiters_buf);
            }
        }
    }
}

/* =========================================================================
 * Deney 3: Yapay Kilitlenme Test Modu (deadlock:1)
 * ========================================================================= */

typedef struct {
    SimContext     *ctx;
    pthread_mutex_t mutex;
    pthread_cond_t  cond;
    int             round;
    int             locked_count;
    int             recover;
    int             idx1;
    int             idx2;
} DeadlockTestCtrl;

typedef struct {
    DeadlockTestCtrl *ctrl;
    int               thread_idx;
    int               first_buf;
    int               second_buf;
    const char       *label;
} DeadlockTesterArg;

/**
 * @brief Zıt sırada iki tampon kilidi almaya çalışarak yapay kilitlenme üretir.
 *
 * İlk kilidi aldıktan sonra diğer test iş parçacığının kendi ilk kilidini
 * almasını bekler; ardından ikinci kilidi trylock döngüsüyle ister.
 * İzleyici döngüyü tespit edip kurtarma (recover) sinyali verdiğinde veya
 * simülasyon sonlandığında kilidini güvenle bırakır.
 */
static void *deadlock_tester_thread(void *arg) {
    DeadlockTesterArg *targ = (DeadlockTesterArg *)arg;
    DeadlockTestCtrl *ctrl = targ->ctrl;
    SimContext *ctx = ctrl->ctx;
    Buffer *b1 = &ctx->buffers[targ->first_buf];
    Buffer *b2 = &ctx->buffers[targ->second_buf];

    int last_round = 0;

    while (ctx->running) {
        /* Yeni tur sinyalini bekle */
        pthread_mutex_lock(&ctrl->mutex);
        while (ctx->running && ctrl->round == last_round) {
            struct timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_nsec += 50 * 1000000L;
            if (ts.tv_nsec >= 1000000000L) {
                ts.tv_sec += 1;
                ts.tv_nsec -= 1000000000L;
            }
            pthread_cond_timedwait(&ctrl->cond, &ctrl->mutex, &ts);
        }
        int cur_round = ctrl->round;
        pthread_mutex_unlock(&ctrl->mutex);

        if (!ctx->running || cur_round == last_round) {
            break;
        }
        last_round = cur_round;

        /* 1. İlk tampon kilidini al */
        tracker_set_waiting(&ctx->tracker, targ->thread_idx, b1->id);
        pthread_mutex_lock(&b1->mutex);
        tracker_set_holder(&ctx->tracker, b1->id, targ->thread_idx);
        log_event(ctx, "%s (deadlock testi): %c tampon kilidini aldı, %c tamponunu bekliyor.",
                  targ->label, b1->name, b2->name);

        /* 2. Diğer test iş parçacığının kendi ilk kilidini almasını bekle */
        pthread_mutex_lock(&ctrl->mutex);
        ctrl->locked_count++;
        pthread_cond_broadcast(&ctrl->cond);
        while (ctx->running && ctrl->locked_count < 2 && !ctrl->recover) {
            struct timespec ts;
            clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_nsec += 20 * 1000000L;
            if (ts.tv_nsec >= 1000000000L) {
                ts.tv_sec += 1;
                ts.tv_nsec -= 1000000000L;
            }
            pthread_cond_timedwait(&ctrl->cond, &ctrl->mutex, &ts);
        }
        pthread_mutex_unlock(&ctrl->mutex);

        /* 3. İlk kilidi tutarken ikinci tampon kilidini iste (ters kilit sırası) */
        tracker_set_waiting(&ctx->tracker, targ->thread_idx, b2->id);

        while (ctx->running) {
            pthread_mutex_lock(&ctrl->mutex);
            int should_recover = ctrl->recover;
            pthread_mutex_unlock(&ctrl->mutex);

            if (should_recover) {
                break;
            }

            if (pthread_mutex_trylock(&b2->mutex) == 0) {
                /* Nadiren kilit boşaldıysa hemen bırak ve çık */
                pthread_mutex_unlock(&b2->mutex);
                break;
            }

            sleep_ms_interruptible(ctx, DEADLOCK_TRYLOCK_SLEEP_MS);
        }

        /* 4. Kurtarma / sonlandırma: bekleme ve sahiplik kayıtlarını temizle, kilidi bırak */
        tracker_set_waiting(&ctx->tracker, targ->thread_idx, -1);
        tracker_release_holder(&ctx->tracker, b1->id, targ->thread_idx);
        pthread_mutex_unlock(&b1->mutex);
        log_event(ctx, "%s (deadlock testi): %c tampon kilidini bıraktı (kurtarma).",
                  targ->label, b1->name);
    }

    return NULL;
}

/* =========================================================================
 * Ana İzleyici İş Parçacığı (deadlock_monitor_thread)
 * ========================================================================= */

void *deadlock_monitor_thread(void *arg) {
    SimContext *ctx = (SimContext *)arg;
    if (ctx == NULL) {
        return NULL;
    }

    int total_nodes = ctx->config.thread_count;
    int dl_idx1 = -1;
    int dl_idx2 = -1;

    bool test_mode_active = false;
    bool ctrl_initialized = false;
    DeadlockTestCtrl ctrl;
    DeadlockTesterArg targ1, targ2;
    pthread_t tester_tids[2];
    int testers_started = 0;

    /* Deney 3 (deadlock:1): A ve B tamponları tanımlıysa yapay kilitlenme testini başlat */
    if (ctx->config.deadlock_mode &&
        ctx->config.buf_size[BUF_A] > 0 &&
        ctx->config.buf_size[BUF_B] > 0 &&
        total_nodes + 2 <= MAX_THREADS) {

        dl_idx1 = total_nodes;
        dl_idx2 = total_nodes + 1;
        total_nodes += 2;

        memset(&ctrl, 0, sizeof(ctrl));
        ctrl.ctx = ctx;
        ctrl.idx1 = dl_idx1;
        ctrl.idx2 = dl_idx2;
        pthread_mutex_init(&ctrl.mutex, NULL);
        pthread_cond_init(&ctrl.cond, NULL);
        ctrl_initialized = true;

        targ1.ctrl = &ctrl;
        targ1.thread_idx = dl_idx1;
        targ1.first_buf = BUF_A;
        targ1.second_buf = BUF_B;
        targ1.label = "DL1";

        targ2.ctrl = &ctrl;
        targ2.thread_idx = dl_idx2;
        targ2.first_buf = BUF_B;
        targ2.second_buf = BUF_A;
        targ2.label = "DL2";

        if (pthread_create(&tester_tids[0], NULL, deadlock_tester_thread, &targ1) == 0) {
            testers_started++;
            if (pthread_create(&tester_tids[1], NULL, deadlock_tester_thread, &targ2) == 0) {
                testers_started++;
                test_mode_active = true;
            }
        }

        if (test_mode_active) {
            log_event(ctx, "Deadlock izleyici başlatıldı (yapay kilitlenme test modu AKTİF).");
        } else {
            log_event(ctx, "Deadlock izleyici başlatıldı (uyarı: test iş parçacıkları başlatılamadı).");
        }
    } else {
        log_event(ctx, "Deadlock izleyici başlatıldı (periyot: %d ms).", DEADLOCK_CHECK_INTERVAL_MS);
    }

    bool deadlock_active = false;
    uint64_t next_trigger_us = get_time_us() + (uint64_t)DEADLOCK_TEST_INITIAL_DELAY_MS * 1000ULL;

    int holder_snap[MAX_BUFFERS];
    int waiting_snap[MAX_THREADS];
    int cycle_nodes[MAX_THREADS];
    int cycle_res[MAX_THREADS];

    /* Bloke iş parçacığı ve kaynak çekişmesi takip dizileri */
    int      wait_res_prev[MAX_THREADS];
    uint64_t wait_since_us[MAX_THREADS];
    uint64_t last_block_log_us[MAX_THREADS];
    uint64_t last_contention_log_us[MAX_BUFFERS];
    int      max_waiters[MAX_BUFFERS];
    uint64_t blocked_events = 0;
    uint64_t contention_events = 0;

    for (int i = 0; i < MAX_THREADS; i++) {
        wait_res_prev[i] = -1;
        wait_since_us[i] = 0;
        last_block_log_us[i] = 0;
    }
    for (int r = 0; r < MAX_BUFFERS; r++) {
        last_contention_log_us[r] = 0;
        max_waiters[r] = 0;
    }

    while (ctx->running) {
        uint64_t now_us = get_time_us();

        /* Test modu aktifse belirli aralıklarla yeni ters-kilit turu tetikle */
        if (test_mode_active && !deadlock_active && now_us >= next_trigger_us) {
            pthread_mutex_lock(&ctrl.mutex);
            ctrl.locked_count = 0;
            ctrl.recover = 0;
            ctrl.round++;
            pthread_cond_broadcast(&ctrl.cond);
            pthread_mutex_unlock(&ctrl.mutex);

            next_trigger_us = now_us + (uint64_t)DEADLOCK_TEST_PERIOD_MS * 1000ULL;
        }

        /* 1. ResourceTracker'dan tutarlı anlık görüntü al */
        pthread_mutex_lock(&ctx->tracker.mutex);
        memcpy(holder_snap, ctx->tracker.holder, sizeof(holder_snap));
        memcpy(waiting_snap, ctx->tracker.waiting_for, sizeof(waiting_snap));
        pthread_mutex_unlock(&ctx->tracker.mutex);

        /* 2. Döngüsel bekleme (WFG Cycle) analizi */
        int cycle_len = 0;
        bool has_cycle = detect_wfg_cycle(total_nodes, holder_snap, waiting_snap,
                                          cycle_nodes, cycle_res, &cycle_len);

        if (has_cycle) {
            if (!deadlock_active) {
                deadlock_active = true;

                uint64_t total_dl = 0;
                pthread_mutex_lock(&ctx->metrics.mutex);
                ctx->metrics.deadlock_count++;
                total_dl = ctx->metrics.deadlock_count;
                pthread_mutex_unlock(&ctx->metrics.mutex);

                char chain[512];
                format_cycle_chain(ctx, cycle_nodes, cycle_res, cycle_len,
                                   dl_idx1, dl_idx2, chain, sizeof(chain));

                log_event(ctx, "[DEADLOCK TESPİT EDİLDİ] Olay #%" PRIu64 " | Zincir: %s",
                          total_dl, chain);

                /* Yapay test modunda tespit sonrası kontrollü kurtarma başlat */
                if (test_mode_active) {
                    pthread_mutex_lock(&ctrl.mutex);
                    ctrl.recover = 1;
                    pthread_cond_broadcast(&ctrl.cond);
                    pthread_mutex_unlock(&ctrl.mutex);
                }
            }
        } else {
            deadlock_active = false;
        }

        /* 3. Uzun süreli bloke olmuş iş parçacıklarını tespit et */
        check_blocked_threads(ctx, total_nodes, waiting_snap, dl_idx1, dl_idx2,
                              now_us, wait_res_prev, wait_since_us,
                              last_block_log_us, &blocked_events);

        /* 4. Kaynak çekişmesini (resource contention) tespit et */
        check_resource_contention(ctx, total_nodes, holder_snap, waiting_snap,
                                  dl_idx1, dl_idx2, now_us,
                                  last_contention_log_us, max_waiters,
                                  &contention_events);

        sleep_ms_interruptible(ctx, DEADLOCK_CHECK_INTERVAL_MS);
    }

    /* Test iş parçacıklarını güvenle sonlandır ve bekle */
    if (ctrl_initialized) {
        if (testers_started > 0) {
            pthread_mutex_lock(&ctrl.mutex);
            ctrl.recover = 1;
            pthread_cond_broadcast(&ctrl.cond);
            pthread_mutex_unlock(&ctrl.mutex);

            for (int i = 0; i < testers_started; i++) {
                pthread_join(tester_tids[i], NULL);
            }
        }
        pthread_cond_destroy(&ctrl.cond);
        pthread_mutex_destroy(&ctrl.mutex);
    }

    /* İzleyici kapanış özeti (kilitlenme sıklığı, bloke ve çekişme sayıları) */
    double elapsed_sec = 0.0;
    if (ctx->metrics.start_time_us > 0) {
        elapsed_sec = (double)(get_time_us() - ctx->metrics.start_time_us) / 1000000.0;
    }
    if (elapsed_sec <= 0.0) {
        elapsed_sec = 1.0;
    }

    uint64_t final_dl_count = 0;
    pthread_mutex_lock(&ctx->metrics.mutex);
    final_dl_count = ctx->metrics.deadlock_count;
    pthread_mutex_unlock(&ctx->metrics.mutex);

    double dl_freq = (double)final_dl_count / elapsed_sec;

    log_event(ctx,
              "Deadlock izleyici özeti | Kilitlenme: %" PRIu64 " (Sıklık: %.4f olay/sn) | "
              "Bloke uyarısı: %" PRIu64 " | Kaynak çekişmesi: %" PRIu64
              " (Maks. eşzamanlı bekleyen A:%d, B:%d)",
              final_dl_count, dl_freq, blocked_events, contention_events,
              max_waiters[BUF_A], max_waiters[BUF_B]);

    return NULL;
}
