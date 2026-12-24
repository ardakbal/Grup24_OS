## e. Deneyler

Aynı üretici–tüketici uygulaması beş farklı yapılandırmayla çalıştırıldı. Her senaryo için ayrı bir süreç başlatıldı. Böylece tamponlar boş, sayaçlar sıfır olarak başladı. Deneyler Windows üzerinde MinGW-w64 GCC 15.2.0 ile derlenmiş aynı program kullanılarak sırayla yürütüldü. Derleyicide O2 optimizasyonu etkinleştirildi. Zaman damgalı terminal çıktısı her deney için ayrı bir dosyaya yönlendirildi.

| Deney | Üretici sayısı × üretim aralığı | Tüketici sayısı × işlem süresi | Tampon kapasitesi | Amaç |
|---|---|---|---|---|
| 1. Düşük yük | 2 × 10 ms | 2 × 10 ms | A = 6 | Dengeli akışı ölçmek |
| 2. Yüksek yük | 10 × 10 ms | 10 × 10 ms | A = 20 | Eşzamanlı erişimin verime etkisini incelemek |
| 3. Kilitlenme | 4 × 10 ms | 5 × 10 ms | A = 5, B = 5 | Ters kilit sırasıyla döngüsel bekleme oluşturmak |
| 4. Darboğaz | 4 × 50 ms | 10 × 10 ms | A = 5 | Üretim yavaşladığında tüketici beklemesini ölçmek |
| 5. Döngüsel bağımlılık | 2 × 100 ms | 10 × 10 ms | A = 5, B = 5 | Ara aktarımları tamamlanan işlerden ayırmak |

İlk iki deneyde ve dördüncü deneyde bütün iş parçacıkları A tamponunu kullandı. Üçüncü deneyde iki üretici A’ya, diğer ikisi B’ye yazdı. Üç son tüketiciye ek olarak birer tüketici A’dan B’ye ve B’den A’ya aktarım yaptı. İki yardımcı test iş parçacığı kilitleri ters sırada istedi. İzleyici her 100 ms’de bir bekleme grafiğini taradı.

Beşinci deneyde iki üretici A’ya yazdı. İki tüketici A’dan B’ye, altı tüketici B’den A’ya aktarım yaptı. Kalan iki tüketici A’dan aldıkları öğelerin işlemini tamamladı. Ara tüketiciler çıkış tamponuna erişmeden önce giriş tamponunun kilidini bıraktı.

Her deneyde çalışma süresi 60 saniyeye ayarlandı. Ölçülen süre başlatma ve kapanış işlemlerini de kapsadı. Her senaryo bir kez çalıştırıldığı için bulgular bu makinedeki koşuları temsil eder. İş parçacığı zamanlaması ve günlük yazma maliyeti farklı ortamlarda sonuçları değiştirebilir.

## f. Performans değerlendirmesi

Üretim ve tüketim verimleri, sırasıyla tamponlara eklenen yeni öğe sayısının ve son tüketicilerin tamamladığı öğe sayısının ölçülen süreye bölünmesiyle hesaplandı. Ara aktarımlar ayrı sayıldı. Süre dolduğunda tamponda kalan veya işlemi tamamlanmayan öğeler tüketim verimine eklenmedi.

Monoton saatle ölçülen kilit alma ve koşul değişkeni bekleme süreleri toplandı. Bu toplam, beklemeden sonuçlananlar ve kapanışta kesilenler dahil tüm tampon çağrılarının sayısına bölünerek ortalama bekleme süresi bulundu. Bloke süresine yalnızca ilk denemede alınamayan kilitler için geçen süre ve dolu ya da boş tampon koşulunda beklenen süre eklendi. Bu ölçüm kilidin yeniden alınmasını da kapsar. İşletim sisteminin iş parçacığını askıya aldığı kesin süreyi göstermez.

Toplam bloke süresi üretici ve tüketicilerin sürelerinin toplamıdır. Birden fazla iş parçacığı aynı anda bekleyebildiği için deney süresini aşabilir. Kilitlenme sıklığı, ayrı döngüsel bekleme olaylarının sayısının izleme süresine bölünmesiyle hesaplandı.

| Deney | Süre (sn) | Üretim (öğe/sn) | Tüketim (öğe/sn) | Ort. bekleme (ms) | Toplam bloke (ms) | Kilitlenme | Olay/sn |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | 60,03 | 115,35 | 115,23 | 0,098 | 1.360,292 | 0 | 0,0000 |
| 2 | 60,05 | 612,83 | 612,48 | 0,577 | 42.472,029 | 0 | 0,0000 |
| 3 | 60,05 | 181,65 | 181,46 | 3,385 | 108.435,766 | 6 | 0,0999 |
| 4 | 60,07 | 62,43 | 62,42 | 71,552 | 537.420,869 | 0 | 0,0000 |
| 5 | 60,03 | 15,89 | 15,89 | 95,792 | 549.270,854 | 0 | 0,0000 |

**Düşük ve yüksek yük.** İlk deneyde 6.925 öğe üretildi ve 6.918 öğenin işlemi tamamlandı. İkinci deneyde tüketim verimi 5,32 katına çıkarken çağrı başına bekleme 0,098 ms’den 0,577 ms’ye yükseldi. Daha fazla iş parçacığı aynı anda çalışırken ortak tampona erişim için daha uzun süre beklendi. Tampon kapasitesi de 6’dan 20’ye çıktığı için verim artışında bu iki değişkenin payı ayrı ayrı belirlenemedi.

**Kilitlenme.** İlk olay 1,1352. saniyede kaydedildi. DL1, A kilidini tutarken B’yi istedi. DL2 ise B kilidini tutarken A’yı istedi. İzleyici döngüyü saptadıktan sonra kurtarma sinyali gönderdi ve test iş parçacıkları kilitlerini bıraktı. Yaklaşık on saniye arayla yinelenen altı olay testin zamanlamasını yansıtır. Bu sıklık normal çalışmadaki kilitlenme olasılığını göstermez.

**Darboğaz.** Dört üreticinin her biri 50 ms aralıkla çalıştığından, diğer maliyetler ihmal edildiğinde toplam üretim kapasitesi saniyede 80 öğedir. Ölçülen üretim 62,43 öğe/sn, tüketim ise 62,42 öğe/sn oldu. On tüketici, üreticilerin sağladığı öğeleri hızla işleyip boş tamponda bekledi. Bu nedenle düşük verime rağmen toplam bloke süresi 537 saniyeyi aştı.

**Döngüsel bağımlılık.** Üreticiler 954 yeni öğe ekledi ve son tüketiciler 954 öğeyi tamamladı. Ayrıca 1.908 ara aktarım gerçekleşti. Bunlar tüketim sayısına eklenseydi verim üç kat yüksek görünecekti. Seyrek üretim ve ara adımlardaki veri bekleyişiyle birlikte en yüksek ortalama bekleme bu deneyde ölçüldü. İzleyici 268 uzun bekleme uyarısı verdi. Tamponlar arasında döngüsel veri akışı bulunmasına rağmen iş parçacıkları iki kilidi aynı anda tutmadığından üçüncü deneydeki kilit döngüsü oluşmadı.

Beş deneyin kısaltılmış terminal kayıtları outputs klasöründeki deney1_cikti.txt ile deney5_cikti.txt arasındaki dosyalarda yer almaktadır. İş parçacığı özetleri ve tespit edilen tüm kilitlenme olayları korunmuştur.
