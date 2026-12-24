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

Üretim verimi, üreticilerin tamponlara başarıyla eklediği
yeni öğe sayısının ölçülen çalışma süresine bölünmesiyle
hesaplanır. Tüketim verimi ise son tüketicilerin işlemini
tamamladığı öğe sayısının çalışma süresine oranıdır.

Ara düğümlerin gerçekleştirdiği aktarımlar ayrı kaydedilir.
Böylece aynı öğenin birden fazla kez sayılması önlenir.

Tampon işlemlerindeki bekleme süreleri monoton saat
kullanılarak mikrosaniye cinsinden ölçülür. Ortalama
bekleme süresi, toplam bekleme süresinin tampon çağrısı
sayısına bölünmesiyle bulunur.

Ortak tampon fonksiyonlarının ölçümleri kilit takibi ve
loglama maliyetlerini de içerdiğinden toplam bloke süresi
tahmini bir değer olarak değerlendirilir.

Kilitlenme sıklığı, ayrı kilitlenme olaylarının sayısının
ölçülen çalışma süresine bölünmesiyle hesaplanır.

| Deney | Tüketim verimi (öğe/sn) | Ort. bekleme (ms) | Tahmini bloke (ms) | Kilitlenme | Sıklık (olay/sn) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 192.98 | 0.063 | 1449.362 | 0 | 0.0000 |
| 2 | 964.70 | 0.158 | 18282.654 | 0 | 0.0000 |
| 3 | 287.79 | 2.091 | 105552.791 | 6 | 0.0999 |
| 4 | 78.96 | 58.095 | 551555.649 | 0 | 0.0000 |
| 5 | 19.67 | 79.386 | 563403.878 | 0 | 0.0000 |

Deney sonuçları, 60 saniyelik çalışmaların terminal
çıktılarından (`outputs/deney1_cikti.txt` – `outputs/deney5_cikti.txt`)
elde edilmiştir.
