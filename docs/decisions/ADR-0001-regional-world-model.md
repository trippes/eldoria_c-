# ADR-0001: Bölgesel Dünya Modeli

- Durum: Kabul edildi
- Tarih: 2026-11-29
- Karar alanı: Dünya geometrisi ve adresleme

## Bağlam

Eldoria birden fazla kıtaya ve çok sayıda coğrafi bölgeye sahip büyük ölçekli prosedürel bir dünya hedefler. Tek parça bir harita yaklaşımı, üretim, bellek, bölgesel veri sahipliği ve simülasyon ölçeklendirmesini zorlaştırabilir.

## Karar

Dünya, bölgesel ve hiyerarşik bir modelle temsil edilecektir:

`World → Continent → GeographicRegion → LocalArea → Chunk → Cell/Entity`

Bu karar, dünyanın küresel bir gezegen veya sonsuz düzlem olmasını zorunlu kılmaz. Dünya geometrisinin matematiksel temsili ayrıca araştırılıp kararlaştırılacaktır.

## Gerekçeler

- Dünya üretimini kıta ve bölge aşamalarına ayırır.
- Bellek ve veri yükleme işlemlerini bölgesel yönetmeye imkân verir.
- Bölgesel simülasyon ayrıntı seviyelerini destekler.
- Üretim ve test kapsamını küçük parçalara ayırır.
- Gelecekte farklı dünya koordinat temsillerine uyarlanabilir.

## Sonuçlar

Olumlu:
- Hiyerarşik veri sahipliği ve bölgesel yükleme için temel sağlar.
- Prosedürel üretim aşamaları birbirinden ayrılabilir.
- Dünya simülasyonu ve görsel yükleme farklı ölçeklerde çalışabilir.

Maliyetler / riskler:
- Bölge sınırları, komşuluk ve koordinat dönüşümleri dikkatle tasarlanmalıdır.
- Bölgesel sınır geçişlerinde arazi ve simülasyon sürekliliği korunmalıdır.
- Hiyerarşinin gereğinden fazla derinleşmesi veri yönetimini karmaşıklaştırabilir.

## Açık konular

- Dünya koordinatlarının matematiksel modeli,
- kıta ve bölge sınırlarının tanımı,
- chunk boyutları,
- yükseklik ve arazi çözünürlüğü,
- bölgeler arası geçiş sözleşmeleri.

## Kabul ölçütü

İlk koordinat prototipi birden fazla bölgeyi çakışmasız adresleyebilmeli ve komşu sınırlarında tutarlı sonuç üretmelidir.
