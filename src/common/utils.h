/**
 * @file utils.h
 * @brief Grup 24 - Çoklu İş Parçacıklı Üretici-Tüketici ve Kilitlenme Analiz Sistemi
 *        Ortak veri yapıları, sabitler ve modüller arası arayüz tanımları.
 *
 * Bu başlık dosyası; sınırlı tampon (bounded buffer), yapılandırma ayrıştırıcı,
 * senkronizasyon, performans metrikleri ve kilitlenme (deadlock) izleme
 * modüllerinin ortak olarak kullandığı veri yapılarını içerir.
 */

#ifndef UTILS_H
#define UTILS_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* =========================================================================
 * Sabit Tanımları
 * ========================================================================= */

#define MAX_THREADS     64   /* Desteklenen maksimum iş parçacığı sayısı */
#define MAX_NAME_LEN    16   /* İş parçacığı kimlik adı uzunluğu (örn: "P1", "C10") */
#define MAX_BUFFERS     2    /* Paylaşılan tampon sayısı: A (0) ve B (1) */
#define MIN_THREADS     3    /* Şartname gereği en az 3 iş parçacığı zorunluluğu */

#define BUF_NONE       -1    /* Tampon bağlantısı yok */
#define BUF_A           0    /* A tamponu indeksi */
#define BUF_B           1    /* B tamponu indeksi */

/* =========================================================================
 * Veri Yapıları
 * ========================================================================= */

/**
 * @brief İş parçacığı çalışma rolü.
 */
typedef enum {
    THREAD_PRODUCER = 0, /* Yalnızca hedef tampona veri üretir (P1>A) */
    THREAD_CONSUMER = 1, /* Yalnızca kaynak tampondan veri tüketir (A>C1) */
    THREAD_HYBRID   = 2  /* Bir tampondan tüketip diğerine üretir (B>C3>A) */
} ThreadType;

/**
 * @brief Dairesel kuyruk (circular queue) tabanlı sınırlı tampon (Bounded Buffer).
 *        Karşılıklı dışlama (mutex) ve dolu/boş bekleme (cond) ile korunur.
 */
typedef struct {
    int             id;         /* Tampon indeksi (BUF_A veya BUF_B) */
    char            name;       /* Tampon adı ('A' veya 'B') */
    int            *data;       /* Dinamik tamsayı dizisi */
    int             capacity;   /* Maksimum öğe kapasitesi */
    int             head;       /* Çıkarma (pop) indeksi */
    int             tail;       /* Ekleme (push) indeksi */
    int             count;      /* Tampondaki mevcut öğe sayısı */
    pthread_mutex_t mutex;      /* Kritik bölge kilidi */
    pthread_cond_t  not_full;   /* Tampon doluyken üreticilerin beklediği koşul */
    pthread_cond_t  not_empty;  /* Tampon boşken tüketicilerin beklediği koşul */
} Buffer;

/**
 * @brief Yapılandırma dosyasından okunan tek bir iş parçacığı tanımı.
 */
typedef struct {
    int        index;           /* 0..thread_count-1 arası benzersiz indeks */
    char       name[MAX_NAME_LEN]; /* İş parçacığı kimliği (örn: "P1", "C3") */
    ThreadType type;            /* Üretici, Tüketici veya Hibrit */
    int        in_buf;          /* Girdi tamponu (BUF_A, BUF_B veya BUF_NONE) */
    int        out_buf;         /* Çıktı tamponu (BUF_A, BUF_B veya BUF_NONE) */
    int        interval_ms;     /* Üretim/tüketim bekleme süresi (milisaniye) */
    bool       reverse_lock;    /* Deney 3: Zıt sırada kilit alma (yapay deadlock) */
} ThreadConfig;

/**
 * @brief Yapılandırma dosyası (.cfg) ayrıştırma sonucu.
 */
typedef struct {
    int          buf_size[MAX_BUFFERS];     /* A ve B tampon boyutları */
    int          duration_sec;              /* Simülasyon çalışma süresi (saniye) */
    int          thread_count;              /* Toplam iş parçacığı sayısı */
    ThreadConfig threads[MAX_THREADS];      /* İş parçacığı yapılandırma listesi */
    bool         deadlock_mode;             /* Yapay kilitlenme test modu */
} SimConfig;

/**
 * @brief Performans analizi metrikleri (2. Üye tarafından güncellenir).
 */
typedef struct {
    pthread_mutex_t mutex;              /* Sayaç erişim kilidi */
    uint64_t        produced_count;     /* Toplam üretilen öğe sayısı */
    uint64_t        consumed_count;     /* Toplam tüketilen öğe sayısı */
    uint64_t        total_wait_us;      /* Toplam kilit/tampon bekleme süresi (us) */
    uint64_t        wait_events;        /* Beklemesiz çağrılar dahil tampon çağrısı sayısı */
    uint64_t        total_block_us;     /* İş parçacıklarının toplam bloke süresi (us) */
    uint64_t        deadlock_count;     /* Tespit edilen kilitlenme (deadlock) sayısı */
    uint64_t        start_time_us;      /* Simülasyon başlangıç zamanı (us) */
    uint64_t        end_time_us;        /* Simülasyon bitiş zamanı (us) */
} Metrics;

/**
 * @brief Kilitlenme (Deadlock) tespiti için kaynak tahsis ve bekleme tablosu.
 *        3. Üye (deadlock.c) bu tablo üzerinde Bekleme Grafiği (WFG) analizi yapar.
 */
typedef struct {
    pthread_mutex_t mutex;                    /* Tablo koruma kilidi */
    int             holder[MAX_BUFFERS];      /* Kaynağı tutan thread indeksi (-1: boş) */
    int             waiting_for[MAX_THREADS]; /* Thread'in beklediği kaynak (-1: yok) */
} ResourceTracker;

/**
 * @brief Tüm simülasyon bileşenlerini bir arada tutan ana bağlam (context).
 */
typedef struct {
    SimConfig            config;              /* Ayrıştırılmış yapılandırma */
    Buffer               buffers[MAX_BUFFERS];/* Paylaşılan A ve B tamponları */
    Metrics              metrics;             /* Performans metrikleri */
    ResourceTracker      tracker;             /* Deadlock kaynak izleme tablosu */
    pthread_mutex_t      log_mutex;           /* Thread-safe loglama kilidi */
    atomic_bool running;                      /* Atomik okumalarla kapanış isteği tüm çalışanlara iletilir. */
} SimContext;

/**
 * @brief Her iş parçacığına (producer/consumer) argüman olarak geçirilen yapı.
 */
typedef struct {
    SimContext   *ctx;          /* Paylaşılan simülasyon bağlamı */
    ThreadConfig *tcfg;         /* Bu iş parçacığının yapılandırması */
} ThreadArg;

/* =========================================================================
 * Fonksiyon Prototipleri (1. Üye - src/common/utils.c)
 * ========================================================================= */

/**
 * @brief Verilen .cfg dosyasını ayrıştırır ve SimConfig yapısını doldurur.
 * @param filepath Yapılandırma dosyasının yolu.
 * @param cfg      Doldurulacak yapılandırma yapısı.
 * @return Başarılıysa 0, hata durumunda -1.
 */
int config_parse(const char *filepath, SimConfig *cfg);

/**
 * @brief Sınırlı tamponu (Bounded Buffer) belirtilen kapasiteyle başlatır.
 */
int buffer_init(Buffer *buf, int id, char name, int capacity);

/**
 * @brief Tampon belleğini ve senkronizasyon nesnelerini serbest bırakır.
 */
void buffer_destroy(Buffer *buf);

/**
 * @brief Tampona öğe ekler; tampon doluysa yer açılana veya simülasyon bitene kadar bekler.
 * @param ctx         Simülasyon bağlamı (running bayrağı, log ve metrik erişimi için).
 * @param buf         Hedef tampon.
 * @param item        Eklenecek tamsayı değer.
 * @param thread_idx  Çağıran iş parçacığının indeksi.
 * @param wait_us_out Kilit alma ve koşul bekleme süresi (us, NULL olabilir).
 * @param block_us_out Çekişmeli kilit ve koşul bekleme süresi (us, NULL olabilir).
 * @return Başarılıysa 0, simülasyon sonlandığı için çıkıldıysa -1.
 */
int buffer_push(SimContext *ctx, Buffer *buf, int item, int thread_idx, uint64_t *wait_us_out, uint64_t *block_us_out);

/**
 * @brief Tampondan öğe çıkarır; tampon boşsa veri gelene veya simülasyon bitene kadar bekler.
 * @param ctx         Simülasyon bağlamı.
 * @param buf         Kaynak tampon.
 * @param item_out    Çıkarılan tamsayı değerin yazılacağı adres.
 * @param thread_idx  Çağıran iş parçacığının indeksi.
 * @param wait_us_out Kilit alma ve koşul bekleme süresi (us, NULL olabilir).
 * @param block_us_out Çekişmeli kilit ve koşul bekleme süresi (us, NULL olabilir).
 * @return Başarılıysa 0, simülasyon sonlandığı için çıkıldıysa -1.
 */
int buffer_pop(SimContext *ctx, Buffer *buf, int *item_out, int thread_idx, uint64_t *wait_us_out, uint64_t *block_us_out);

/**
 * @brief Simülasyon sonlandırılırken tamponlarda bekleyen tüm iş parçacıklarını uyandırır.
 */
void buffer_broadcast_all(Buffer *buf);

/**
 * @brief Monotonik saat üzerinden mikrosaniye cinsinden zaman damgası döndürür.
 */
uint64_t get_time_us(void);

/**
 * @brief Thread-safe zaman damgalı log çıktısı yazar.
 */
void log_event(SimContext *ctx, const char *fmt, ...);

/**
 * @brief Performans metrikleri yapısını başlatır ve temizler.
 */
void metrics_init(Metrics *m);
void metrics_destroy(Metrics *m);
void metrics_print_summary(SimContext *ctx);

/**
 * @brief Kaynak izleme (deadlock tracker) tablosunu yönetir.
 */
void tracker_init(ResourceTracker *t);
void tracker_destroy(ResourceTracker *t);
void tracker_set_waiting(ResourceTracker *t, int thread_idx, int buf_id);
void tracker_set_holder(ResourceTracker *t, int buf_id, int thread_idx);
void tracker_release_holder(ResourceTracker *t, int buf_id, int thread_idx);

#endif /* UTILS_H */
