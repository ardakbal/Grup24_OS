## e. Deneyler

Her senaryo 60 saniye için yapılandırılır. Aynı makinede, aynı derleyici seçenekleri ve aynı log hedefiyle çalıştırılır. Her koşudan önce tamponlar boşaltılır ve sayaçlar sıfırlanır. Her koşunun sonunda terminal çıktısı, ölçülen süre ve varsa kilitlenme zinciri saklanır.

| Deney | Üreticiler | Tüketiciler | Tampon kapasitesi | İncelenen etki |
| --- | --- | --- | --- | --- |
| 1. Düşük yük | 2 × 10 ms | 2 × 10 ms | A = 6 | Dengeli akış için referans |
| 2. Yüksek yük | 10 × 10 ms | 10 × 10 ms | A = 20 | Eşzamanlı erişim arttığında verim ve bekleme |
| 3. Kilitlenme | 4 × 10 ms | 5 × 10 ms | A = 5, B = 5 | Özel test modunda ters kilit sırasının etkisi |
| 4. Darboğaz | 4 × 50 ms | 10 × 10 ms | A = 5 | Yavaş üretim nedeniyle boş tampon beklemeleri |
| 5. Döngüsel bağımlılık | 2 × 100 ms | 10 × 10 ms | A = 5, B = 5 | Ara aktarımlar ile tamamlanan işlerin ilişkisi |

Üçüncü deneyde iki iş parçacığı, ilk kilitlerini tutarken diğerinin kaynağını ister. İzleyicinin kaydettiği zincir ve tespit zamanı incelenir. Beşinci deneyde iki üretici A’ya yazar. İki tüketici A’dan B’ye, altısı B’den A’ya aktarım yapar. Kalan iki tüketici A’dan aldığı öğeleri işleyerek akışı sonlandırır. Veri akışının döngü içermesi tek başına kilitlenme kanıtı sayılmaz.

## f. Performans değerlendirmesi

Verim, son tüketicilerin işlemeyi bitirdiği öğe sayısının ölçülen deney süresine bölünmesiyle bulunur. Bir öğenin ara tamponlar arasında birden çok kez taşınması verimi artırmaz. Süre dolduğunda kuyrukta veya işlemde kalan öğeler tamamlanmış sayılmaz.

Her iş parçacığı için çekişmeli kilit alma ve koşul bekleme süreleri monoton saatle mikrosaniye cinsinden ölçülür. Koşul beklemesi, kilidin yeniden alınmasına kadar sürer. Yapılandırılan işlem uykusu bu süreye katılmaz. Toplam bloke süresi, bütün iş parçacıklarının bekleme sürelerinin toplamıdır. Eşzamanlı beklemeler nedeniyle 60 saniyeyi aşabilir. Ortalama bekleme, toplam bloke süresinin bekleme sayısına bölümüdür. Hiç bekleme yoksa sıfır gösterilir. Kilitlenme sıklığı, ayrı kilitlenme olaylarının sayısının geçen saniyeye bölümüdür. Aynı kesintisiz döngü tekrar tarandığında yeni olay sayılmaz.

| Deney | Verim (öğe/sn) | Ort. bekleme (µs) | Toplam bloke (µs) | Kilitlenme sayısı | Sıklık (olay/sn) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | — | — | — | — | — |
| 2 | — | — | — | — | — |
| 3 | — | — | — | — | — |
| 4 | — | — | — | — | — |
| 5 | — | — | — | — | — |

**Taslak notu.** Çizgiler ölçüm bekleyen alanları gösterir. Son raporda terminal özetlerinden tabloyu doldurun. İlk iki deneyde iş parçacığı sayısı ve tampon kapasitesi birlikte değiştiğinden verim farkını tek bir etkene bağlamayın. Dördüncü deneyde üreticilerin kuramsal toplam hızı saniyede 80 öğedir. Ölçülen verimi bu değerle ve tüketicilerin bloke süreleriyle karşılaştırın. Beşinci deneyde ara aktarım sayılarını son tüketicilerin tamamladığı öğelerden ayrı değerlendirin.
