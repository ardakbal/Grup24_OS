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
│   ├── deney1_cikti.txt
│   ├── deney2_cikti.txt
│   ├── deney3_cikti.txt
│   ├── deney4_cikti.txt
│   └── deney5_cikti.txt
└── src/
    ├── main.c
    ├── producer.c
    ├── producer.h
    ├── consumer.c
    ├── consumer.h
    ├── deadlock.c
    ├── deadlock.h
    └── common/
        ├── utils.c
        └── utils.h
```

## Derleme ve Çalıştırma

Proje C11 destekli GCC (`-std=c11 -Wall -Wextra -O2 -pthread`) ve POSIX thread (`pthread`) kütüphanesi ile `make` kullanılarak derlenir:

```bash
make
```

Derleme sonucunda oluşan `sim` çalıştırılabilir dosyasını bir yapılandırma (`.cfg`) dosyasıyla çalıştırabilirsiniz:

```bash
./sim configs/deney1_dusuk_yuk.cfg
```

Varsayılan deneyi (`configs/deney1_dusuk_yuk.cfg`) derleyip doğrudan çalıştırmak için:

```bash
make run
```

Derleme çıktılarını (`build/` ve `sim`) temizlemek için:

```bash
make clean
```

## Deneyler ve Rapor

[Teknik Rapor (PDF)](docs/REPORT.pdf) · [Terminal Kayıtları](outputs/)

Her yapılandırma 60 saniye çalışır. Üçüncü senaryoda (`deadlock:1`) iki yardımcı iş parçacığı ters sırada kilit alarak yapay kilitlenme oluşturur. Beşinci senaryoda öğeler iki tampon arasında dolaşır; yalnızca son tüketicilerin tamamladığı öğeler tüketim verimine katılır.

Linux veya WSL üzerinde beş deneyi sırayla çalıştırmak ve tam günlükleri teslim kayıtlarından ayrı tutmak için aşağıdaki komutları proje kökünde çalıştırın:

```bash
make
mkdir -p runs
for cfg in configs/deney*.cfg; do
    ./sim "$cfg" > "runs/$(basename "$cfg" .cfg).txt" || exit 1
done
```

Rapordaki ölçümler Windows üzerinde MinGW-w64 GCC 15.2.0 ile alınmıştır. İşletim sistemi, zamanlayıcı ve günlük hedefi sonuçları etkileyebilir.

## Yapılandırma Dosyası (`.cfg`) Formatı

```text
A[22]       // Paylaşılan A tamponunun boyutu
B[12]       // Paylaşılan B tamponunun boyutu
t:60        // Çalışma süresi (saniye)
deadlock:1  // (İsteğe bağlı) Yapay kilitlenme test modunu etkinleştirir

P1>A        // P1 üreticisi A tamponuna veri üretir
A>C1        // C1 tüketicisi A tamponundan veri tüketir
B>C3>A      // C3 ara düğümü B'den tüketir ve A'ya üretir

P1:10       // P1 üreticisi her 10 ms'de bir öğe üretir
C1:10       // C1 tüketicisi her 10 ms'de bir öğe tüketir
```

## Modül Arayüzleri

`src/main.c` aşağıdaki iş parçacığı giriş fonksiyonlarını çağırır:

- **`src/producer.h` (2. Üye):** `void *producer_thread(void *arg);` (`arg` → `ThreadArg *`)
- **`src/consumer.h` (2. Üye):** `void *consumer_thread(void *arg);` (`arg` → `ThreadArg *`, hem tüketici hem hibrit düğümler)
- **`src/deadlock.h` (3. Üye):** `void *deadlock_monitor_thread(void *arg);` (`arg` → `SimContext *`)

Ortak veri yapıları ve senkronizasyon fonksiyonları `src/common/utils.h` içinde tanımlıdır.
