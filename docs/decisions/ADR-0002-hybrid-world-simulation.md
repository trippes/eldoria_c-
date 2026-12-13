# ADR-0002: Hibrit Dünya Simülasyonu

- Durum: Kabul edildi
- Tarih: 2026-11-29
- Karar alanı: Dünya simülasyon ayrıntısı

## Bağlam

Birden fazla kıtaya yayılan büyük bir dünyada bütün bölgeleri her zaman en yüksek ayrıntı seviyesinde simüle etmek gereksiz işlem ve bellek maliyeti oluşturabilir. Bununla birlikte, oyuncudan uzakta gerçekleşen önemli olayların yok sayılması yaşayan dünya hedefiyle çelişir.

## Karar

Hibrit simülasyon uygulanacaktır. Simülasyon ayrıntısı bölgenin etkinlik durumuna, oyuncuyla ilişkisine ve olay önemine göre değişecektir.

İlk kavramsal seviyeler:

- yüksek ayrıntılı yerel simülasyon,
- orta ayrıntılı bölgesel simülasyon,
- düşük ayrıntılı/toplulaştırılmış uzak simülasyon,
- olay veya etkileşim nedeniyle yeniden etkinleştirme.

Bu seviyelerin sayısal eşikleri ve her sistem için hangi hesapların yapılacağı henüz belirlenmemiştir.

## Temel kurallar

1. Simülasyon zamanı render FPS değerinden bağımsızdır.
2. Bölge son simülasyon zamanını veya eşdeğer ilerleme bilgisini tutmalıdır.
3. Düşük ayrıntı düzeyi, önemli olayların kaybolmasına neden olmamalıdır.
4. Ayrıntı seviyesi değişirken durum tutarlılığı korunmalıdır.
5. Uzak bölge tekrar etkinleştiğinde gerekli zaman aralığı tanımlı catch-up kurallarıyla işlenmelidir.
6. Yaklaşık hesaplar ile kesin işlenmesi gereken olaylar sistem bazında belgelenmelidir.

## Gerekçeler

- Büyük dünya ölçeğinde maliyeti yönetir.
- Oyuncudan uzak bölgelerin de yaşamasını sağlar.
- Önemli olayları bölgesel uzaklıktan bağımsız koruyabilir.
- Simülasyon sistemlerine farklı doğruluk ve maliyet seçenekleri sunar.

## Sonuçlar ve riskler

- Her simülasyon sistemi için düşük ayrıntı modeli ayrıca tasarlanmalıdır.
- Özet ve ayrıntılı simülasyon arasında geçiş karmaşıktır.
- Zaman, olay sırası ve deterministik sonuçlar dikkatle yönetilmelidir.
- Basitleştirme hataları uzun vadede nüfus, kaynak veya ekonomi tutarsızlıkları oluşturabilir.

## Kararların güncel durumu

Bu ADR'de başlangıçta açık bırakılan konular, GY-09 Bağlayıcı Teknik Sözleşmesi ve Uygulama Öncesi Tasarım Netleştirmesi belgelerinde ayrıntılandırılmıştır.

- Simülasyon ayrıntı seviyelerinin davranışları Teknik Sözleşme §5'te tanımlanmıştır.
- Bölge yaşam döngüsü ve aktivasyon politikası §6'da tanımlanmıştır. Sayısal eşikler ölçüm ve doğrulama gerektirdiğinden sürümlü politika parametreleri olarak bırakılmıştır.
- Olay sınıfları, sıralama ve saklama kuralları §8'de tanımlanmıştır.
- Catch-up davranışı §7'de tanımlanmıştır. İlk güvenli yürütüm politikaları ExactSequential ve DeferredExactCatchUp'tır.
- Simülasyon zaman çözünürlüğü mevcut WorldClock ve SimulationRuntime sözleşmelerine tabidir. GY-09 ikinci bir zaman otoritesi oluşturmaz.

Bu ayrıntılandırmalar ADR'nin temel kararını değiştirmez; kararın teknik uygulama sınırlarını netleştirir.

GY-09 uygulamasına geçiş, Teknik Sözleşme §17'deki A–E mimari kapılarının tamamının kanıtlanmasına bağlıdır.

## Kabul ölçütü

Bir bölge düşük ayrıntıda ilerletildikten sonra yüksek ayrıntıya alındığında temel nüfus, kaynak ve olay tutarlılığını korumalıdır.
