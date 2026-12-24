# Grup 24 — Çoklu İş Parçacıklı Üretici-Tüketici ve Deadlock Analiz Sistemi

Sakarya Üniversitesi | Bilgisayar Mühendisliği Bölümü | 2026–2027 Güz | İşletim Sistemleri Dersi Projesi.

## Grup Üyeleri

| Üye                  | Öğrenci No | Rol                                                                      |
|:-------------------- |:---------- |:------------------------------------------------------------------------ |
| Arda AKBAL           | B231210024 | Proje Yürütücüsü — Mimari, Config Parser, Bounded Buffer, Senkronizasyon |
| Nureddin Can ERDEĞER | B231210041 | Üretici/Tüketici İş Parçacıkları, Loglama ve Performans Metrikleri       |
| Abdülsamet AKAN      | B241210060 | Kilitlenme (Deadlock) Tespit Modülü ve 5 Deney Senaryosu                 |

## Dizin Yapısı

```text
Grup24_OS/
├── Makefile
├── README.md
├── configs/
│   ├── deney1_dusuk_yuk.cfg
│   ├── deney2_yuksek_yuk.cfg
│   ├── deney3_kilitlenme.cfg
│   ├── deney4_darbogaz.cfg
│   └── deney5_dongusel.cfg
├── docs/
│   └── REPORT.pdf
├── outputs/
└── src/
    ├── main.c
    ├── producer.c / producer.h
    ├── consumer.c / consumer.h
    ├── deadlock.c / deadlock.h
    └── common/
        ├── utils.c
        └── utils.h
```

## Derleme ve Çalıştırma

Proje POSIX thread (`pthread`) kütüphanesi ile Linux/WSL ortamında `make` kullanılarak derlenir:

```bash
make
```

Derleme sonucunda oluşan `sim` çalıştırılabilir dosyasını bir yapılandırma (`.cfg`) dosyasıyla çalıştırabilirsiniz:

```bash
./sim configs/deney1_dusuk_yuk.cfg
```

Derleme dosyalarını temizlemek için:

```bash
make clean
```

## Yapılandırma Dosyası (`.cfg`) Formatı

```text
A[22]       // Paylaşılan A tamponunun boyutu
B[12]       // Paylaşılan B tamponunun boyutu
t:60        // Çalışma süresi (saniye)

P1>A        // P1 üreticisi A tamponuna veri üretir
A>C1        // C1 tüketicisi A tamponundan veri tüketir
B>C3>A      // C3 ara düğümü B'den tüketir ve A'ya üretir

P1:10       // P1 üreticisi her 10 ms'de bir öğe üretir
C1:10       // C1 tüketicisi her 10 ms'de bir öğe tüketir
```

## Modül Arayüzleri (Ekip Entegrasyon Kontratı)

`src/main.c` aşağıdaki iş parçacığı giriş fonksiyonlarını çağırır:

- **`src/producer.h` (2. Üye):** `void *producer_thread(void *arg);` (`arg` → `ThreadArg *`)
- **`src/consumer.h` (2. Üye):** `void *consumer_thread(void *arg);` (`arg` → `ThreadArg *`, hem tüketici hem hibrit düğümler)
- **`src/deadlock.h` (3. Üye):** `void *deadlock_monitor_thread(void *arg);` (`arg` → `SimContext *`)

Ortak veri yapıları ve senkronizasyon fonksiyonları `src/common/utils.h` içinde tanımlıdır.
