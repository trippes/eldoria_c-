# GY-05 — Kıtalar ve Büyük Ölçekli Coğrafya Kapanış Raporu

- **Durum:** KAPATILDI — kabul ölçütleri karşılandı
- **Tamamlanma tarihi:** 2026-12-03
- **Uygulama deposu:** `trippes/eldoria_c-`
- **Uygulama dalı:** `feature/procedural-generation-core`
- **Kapanış raporunun bulunduğu dal:** `docs/foundation`
- **Son uygulama commit'i:** `238a72fce10b6cd8ebf6048c2be25b53d3f3ccb7`
- **Mimari plan:** [GY-05 — Makro Coğrafya Planı](stage-5-macro-geography-plan.md)
- **Uygulama sözleşmesi:** [Makro Coğrafya Üretimi](https://github.com/trippes/eldoria_c-/blob/feature/procedural-generation-core/docs/architecture/macro-geography-generation.md)
- **Teknik karar kaydı:** [ADR-0008 — Makro Coğrafya Sözleşmeleri](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/decisions/ADR-0008-macro-geography-contracts.md)
- **Ayrıntılı kabul kaydı:** [GY-05 Kabul Kaydı](https://github.com/trippes/eldoria_c-/blob/feature/procedural-generation-core/docs/architecture/stage-5-macro-geography-acceptance.md)

## 1. Yönetici özeti

GY-05, mevcut GY-04 prosedürel üretim çekirdeğinin üzerine entegre edilen deterministik makro coğrafya üretim katmanı olarak tamamlandı. Sistem; sonlu dünya sınırlarından örnekleme ızgarası oluşturur, kara/deniz dağılımını belirler, bağlantılı kara kütlelerini sınıflandırır, büyük ölçekli yükselti ve dağ kuşaklarını üretir, drenaj yönlerini ve havza kimliklerini hesaplar.

Uygulama mevcut GenerationGraph, seed türetme politikası, GY-03 dünya koordinatları ve ContinentId kimliğiyle bütünleşiktir. Yeni ve paralel bir üretim grafiği veya RNG altyapısı kurulmamıştır. Dört zorunlu CI yapılandırmasının tamamı başarılı olmuş; her yapılandırmada 226 CTest testi geçmiştir. Küçük, orta ve büyük benchmark profilleri 256 MiB tepe süreç belleği sınırını aşmamıştır. Üç profilin içerik ve metadata hash değerleri dört yapılandırmada da birebir aynı çıkmıştır.

**Kapanış kararı: GY-05 kabul edilmiştir.** GY-06'ya geçiş için GY-05 kapsamında açık bir kod veya test engeli bulunmamaktadır.

## 2. Gerçekleştirilen kapsam

GY-05'in çıktısı tek bir `MacroGeography` artefaktıdır. Artefakt; WorldId ve WorldBounds metadata'sını, örnekleme boyutlarını, sürüm bilgilerini, seed bilgisini, satır öncelikli örnekleri ve büyük kara kütlelerine ait özetleri taşır.

Uygulanan üretim adımları:

1. **InputValidation:** World Definition, dünya sınırları ve makro coğrafya yapılandırmasının doğrulanması.
2. **MacroDomainPartition:** İşaretli ve yarı açık WorldBounds alanının deterministik örnekleme hücrelerine bölünmesi.
3. **LandSeaField:** Hedef kara oranını tam örnek sayısıyla sağlayan deterministik kara/deniz alanı.
4. **LandmassClassification:** Dört komşulu bağlantılı bileşenlerin belirlenmesi ve büyük kara kütlesi, ada, küçük parça olarak sınıflandırılması.
5. **MacroReliefField:** Kara ve deniz için işaretli tamsayı makro yükselti alanı.
6. **MountainBelts:** Dağ adaylarının ve bağlantılı dağ kuşaklarının belirlenmesi.
7. **DrainageAndBasins:** Drenaj yönleri, okyanus çıkışları, sınır çıkışları ve kapalı havza uçlarının hesaplanması.
8. **GeographyValidation:** Üretilen coğrafi verinin bütünlük ve değişmezlerinin doğrulanması.
9. **MacroGeographyAssembly:** Doğrulanmış verinin tek genel artefakta dönüştürülmesi.

Bu adımlar GY-04'ün mevcut GenerationGraph mekanizması üzerinden tek iş parçacıklı ve deterministik sırada yürütülür.

## 3. Mimari sözleşmeler ve korunan altyapı

- GY-03'ün işaretli grid koordinatları, sonlu ve yarı açık WorldBounds sözleşmesi ile dünya adresleme sistemi değiştirilmedi.
- Büyük kara kütleleri için mevcut güçlü `ContinentId` türü yeniden kullanıldı. Ada ve küçük parçalar artefakt-yerel kara kütlesi kimlikleri taşır.
- Makro örnekleme çözünürlüğü `MacroGeographyConfiguration` tarafından yönetilir ve ChunkDimensions değerinden bağımsızdır.
- GY-04'ün `GenerationGraph`, `GenerationContext`, seed türetme ve deterministik RNG altyapısı korundu.
- Seed politikası `eldoria-fnv1a64-splitmix64-v1` olarak korundu; kara/deniz, yükselti ve dağ kuşakları ayrı sürümlü RNG alanları kullanır.
- Sınıflandırma ve drenaj gibi deterministik dönüşümler RNG tüketmez.
- WorldClock, zaman çekirdeği ve simülasyon ilerletme yetkisi değiştirilmedi.
- Kıta özetlerinin AABB sınırları gerçek poligon değildir ve birbirleriyle örtüşebilir. Bunlar World Foundation ebeveyn-çocuk hiyerarşisinde kardeş alanların çakışmama sözleşmesine tabi coğrafi kayıtlar olarak kullanılmamalıdır.
- Drenaj grafiğinde her kara bağlantısı `(elevation, row-major sample index)` sıralamasında kesin olarak daha düşük bir potansiyele ilerler. Bu kural döngü oluşmasını engeller; okyanus, dünya sınırı ve kapalı havza uçları açıkça temsil edilir.

Ayrıntılı veri alanları, algoritmalar ve kanonik serileştirme sırası uygulama sözleşmesinde ve ADR-0008'de tanımlanmıştır.

## 4. Test ve kabul sonuçları

Son uygulama CI çalışması dört yapılandırmanın tamamında başarılıdır:

| CI yapılandırması | Sonuç |
|---|---|
| Ubuntu Debug | BAŞARILI |
| Ubuntu Release | BAŞARILI |
| Windows MSYS2 UCRT64 Debug | BAŞARILI |
| Windows MSYS2 UCRT64 Release | BAŞARILI |

Her yapılandırmada **226/226 CTest testi** geçmiştir. Test kapsamı; WorldBounds bölümlenmesi, negatif ve geniş koordinat aralıkları, örnekleme çözünürlüğünün chunk boyutlarından bağımsızlığı, geçersiz yapılandırma ve bellek bütçesi reddi, bağlantılı kara bileşenleri, kıta kimlikleri ve özetleri, yükselti/dağ alanları, drenaj komşuluğu ve döngüsüzlük, RNG alanı yalıtımı, deterministik çıktı ve kanonik hash doğrulamasını içerir.

- [Uygulama ve dört yapılandırmalı CI doğrulaması — run 47139170997](https://github.com/trippes/eldoria_c-/actions/runs/47139170997)
- [Son dokümantasyon commit'i için CI doğrulaması — run 47140247378](https://github.com/trippes/eldoria_c-/actions/runs/47140247378)

İkinci çalışma, son kabul belgesi commit'i `238a72f` üzerinde tamamlanmış ve başarılıdır.

### Kabul ölçütleri

| Ölçüt | Sonuç | Kanıt |
|---|---|---|
| Birden fazla kıta ve kara kütlesi üretimi | GEÇTİ | Bağlantılı bileşen sınıflandırma testleri ve yedi seed'lik regresyon kümesi |
| Kara/deniz dağılımının deterministik olması | GEÇTİ | Tam hedef örnek sayısı ve sabit hash fikstürleri |
| Büyük ölçekli yükselti ve dağ kuşakları | GEÇTİ | Alan invariantları ve dağ kuşağı testleri |
| Drenaj ve havza verisinin tutarlılığı | GEÇTİ | Çıkış/uç invariantları ve döngüsüzlük testleri |
| Dünya sınırı ve coğrafi örnekleme tutarlılığı | GEÇTİ | İşaretli WorldBounds, bölümlenme ve sınır testleri |
| Dört platform/yapılandırma CI kontrolü | GEÇTİ | Ubuntu Debug/Release ve Windows UCRT64 Debug/Release |
| GY-03 ve GY-04 regresyonları | GEÇTİ | Dört CI yapılandırmasında test paketi |
| Kanonik içerik ve metadata hash tutarlılığı | GEÇTİ | Üç benchmark profili, dört CI yapılandırması |
| Performans ve bellek bütçesi | GEÇTİ | Üç benchmark profili, 256 MiB tepe bellek sınırı |
| Ruff kapsamının incelenmesi | GEÇTİ — uygulanamaz | Çalışma dalında Python kaynak veya Ruff yapılandırması yok |

## 5. Determinizm ve hash sonuçları

Kanonik içerik hash'i, nesne belleğini veya padding alanlarını hash'lemek yerine sabit genişlikli alanları açık sırada ve little-endian biçimde serileştirir. Dünya kimliği içerik hash'inden ayrılmıştır; seed ve üretim yapılandırması metadata hash'ine dahildir.

Aşağıdaki değerler Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug ve Windows MSYS2 UCRT64 Release yapılandırmalarında aynı çıkmıştır:

| Profil | Örnek sayısı | İçerik hash'i | Metadata hash'i |
|---|---:|---:|---:|
| Small 128×64 | 8.192 | 8012015083033248816 | 1008415760837724474 |
| Medium 512×256 | 131.072 | 15277443469925490286 | 2224479128646402 |
| Large 2048×1024 | 2.097.152 | 3039205577542590012 | 719834451366165133 |

Yedi seed'lik regresyon kümesi `1, 2, 3, 17, 42, 99, 1234567` değerlerini kullanır. Her seed için kara oranı 399.902 ppm olarak sabit kalmıştır. Gözlenen toplam kara kütlesi sayısı 3–8; büyük kıta sayısı 2–5; ada sayısı 1–3; küçük parça sayısı 0–1; dağ kuşağı sayısı 2–6 aralığındadır. Bu rapor, kıta zarf sınırlarının örtüşebildiğini de doğrular.

## 6. Performans ve bellek ölçümleri

Ölçümler dört CI runner/yapılandırma sonucunun aralıklarını gösterir. Tepe süreç belleği geçici tahsisleri de içerir.

| Profil | Örnek | Kanonik artefakt boyutu | Süre aralığı | Tepe süreç belleği |
|---|---:|---:|---:|---:|
| Small 128×64 | 8.192 | 295.122 bayt | 1–8 ms | 3,90–5,60 MB |
| Medium 512×256 | 131.072 | 4.718.898 bayt | 17–136 ms | 11,20–12,99 MB |
| Large 2048×1024 | 2.097.152 | 75.497.730 bayt | 401–2.733 ms | 129,2–131,0 MB |

Üç profilin tamamı 256 MiB tepe süreç belleği sınırının altında kalmıştır. Büyük profilin örnek dizisi 100.663.296 bayttır; dört kıta özeti 192 bayt kullanmıştır. Benchmark raporları ve seed regresyon raporu CI artifact'leri olarak yüklenmiştir.

**Ölçüm sınırlaması:** Kullanıcının fiziksel 4 GiB RAM hedef makinesinde doğrudan benchmark yapılmamıştır. Bu nedenle CI ölçümleri doğrulanmış performans kanıtıdır; hedef donanım üzerinde ayrıca yerel ölçüm yapılması önerilir. Süre değerleri runner farklılıkları nedeniyle sert kabul eşiği değildir; bellek sınırı sert eşiktir.

## 7. Ruff denetimi

Son uygulama dalında `.py` veya `.pyi` Python dosyası, `pyproject.toml` ya da Ruff yapılandırması bulunmamaktadır. GY-05'e Python yardımcı aracı eklenmemiştir. Bu nedenle Ruff çalıştırılmamıştır; C++ kaynakları Ruff'a verilmemiştir.

## 8. Kapsam dışında bırakılan sistemler

Aşağıdaki sistemler GY-05'in parçası değildir ve bu kapanışla tamamlanmış sayılmaz:

- iklim ve mevsimsel sıcaklık/yağış simülasyonu,
- biyom sınıflandırması,
- nehir debisi, erozyon ve hidrodinamik,
- ekoloji, bitki ve hayvan popülasyonları,
- doğal kaynaklar ve kaynak döngüleri,
- yerleşimler ve toplum simülasyonu,
- dünya kalıcılığı ve coğrafi değişikliklerin kaydı,
- renderer, streaming, cache ve paralel üretim.

Bu sınırlar bilinçli olarak korunmuştur. GY-05 yalnızca makro coğrafya verisini üretir; sonraki sistemler bu veriyi tüketir.

## 9. Kapanış kararı ve sonraki aşamaya devir

**GY-05 KAPATILDI.** Kod, mimari sözleşme, otomatik testler, çoklu seed regresyonu, çapraz platform deterministik hash doğrulaması ve benchmark kanıtları tamamlanmıştır. Son uygulama commit'i `238a72fce10b6cd8ebf6048c2be25b53d3f3ccb7` olarak kaydedilmiştir.

Bu rapor yazıldığında bir sonraki yol haritası aşaması **GY-06 — İklim ve Biyomlar** olarak belirlenmişti. Bu tarihsel devir kararı, GY-06'nın tamamlanmasıyla yerine getirilmiştir. GY-06, GY-05'in makro yükselti, kara/deniz, dağ kuşağı ve coğrafi konum verilerini girdi olarak kullanmış; GY-05 algoritmalarını yeniden yazmadan mevcut GenerationGraph'a sürümlü üretim aşamaları olarak entegre edilmiştir. GY-06'nın güncel kabul ve teknik kayıtları [GY-06 Kabul Kaydı](stage-6-climate-biomes-acceptance.md), [GY-06 Mimari Planı](stage-6-climate-biomes-plan.md) ve [ADR-0009](../decisions/ADR-0009-climate-biome-generation.md) içindedir. Güncel sıradaki aşama GY-07 — Ekoloji ve Canlı Sistemlerinin Temeli'dir.

Bu rapor `docs/foundation` dalına kapanış kaydı olarak eklenmiştir. Uygulama kodu ve ayrıntılı teknik kabul kanıtları `feature/procedural-generation-core` dalında kalır. Bu işlem uygulama dalını birleştirmez, yeniden tabanlamaz ve başka bir dala taşımaz.
