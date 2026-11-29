# ADR-0003: Görsel Altyapının Simülasyonla Paralel Geliştirilmesi

- Durum: Kabul edildi
- Tarih: 2026-11-29
- Karar alanı: Görsel altyapı geliştirme sırası ve bağımlılıkları

## Bağlam

Eldoria'nın önceliği yaşayan dünya simülasyonudur. Bununla birlikte prosedürel arazi, biyomlar, bölge sınırları, yükleme ve simülasyon ayrıntı seviyeleri yalnızca metin çıktılarıyla doğrulanmakta zorlanabilir.

Görsel altyapıyı tamamen sona bırakmak, dünya sistemlerinin gözlemlenmesini ve erken teknik doğrulamayı zorlaştırabilir. Buna karşılık erken dönemde tam oyun sunumuna yönelmek de temel dünya geliştirmesini dağıtabilir.

## Karar

Görsel altyapı, dünya simülasyonuyla paralel geliştirilecektir. İlk kapsamı teknik debug görselleştirmesi ve doğrulama araçlarıdır; nihai oyun sunumu değildir.

İlk görsel hedefler:

- pencere ve giriş doğrulaması,
- dünya ve bölge sınırlarının gösterimi,
- yükseklik ve biyom katmanları,
- chunk ve bölge etkinlik durumu,
- simülasyon ayrıntı seviyeleri,
- canlı ve kaynak verilerinin debug gösterimi.

## Mimari kurallar

1. Renderer simülasyon durumunun sahibi değildir.
2. Simülasyon, renderer veya grafik API'si olmadan çalışabilmelidir.
3. Renderer veriyi salt okunur arayüz veya snapshot üzerinden tüketmelidir.
4. Render kare hızı simülasyon zamanını belirleyemez.
5. Görsel prototip, simülasyon testlerinin yerine geçmez.
6. Nihai grafik API'si ve render mimarisi prototip ve donanım değerlendirmesi sonrası seçilir.

## Gerekçeler

- Dünya üretimi ve simülasyon erken gözlemlenebilir.
- Teknik hatalar daha erken fark edilebilir.
- Simülasyon ile görsel sunum arasında gevşek bağlılık korunur.
- Nihai sanat ve kullanıcı arayüzü geliştirmesine erken girilmez.

## Sonuçlar ve riskler

- Görsel debug araçları için sınırlı bir renderer altyapısı erken oluşturulmalıdır.
- Veri aktarım sözleşmeleri tasarlanmalıdır.
- Debug çizimi ile nihai renderer ihtiyaçları birbirine karıştırılmamalıdır.

## Açık konular

- Grafik API'si,
- render backend mimarisi,
- debug görselleştirme veri aktarımı,
- render ve simülasyon thread modeli.

## Kabul ölçütü

Dünya üretimi ve simülasyon testleri renderer olmadan çalışabilmeli; aynı dünya verisi ayrıca debug renderer üzerinden gözlemlenebilmelidir.
