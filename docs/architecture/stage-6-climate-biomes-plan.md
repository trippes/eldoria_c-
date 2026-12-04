# GY-06 — İklim ve Biyomlar: Mimari Plan

- Durum: Mimari plan uygulandı; GY-06 kabul edildi (2026-12-04).
- Aşama: GY-06
- Kod çalışma dalı: `feature/climate-biomes`
- Mimari belge dalı: `docs/foundation`
- Ön koşul: GY-05 Makro Coğrafya tamamlandı ve kabul edildi.
- Dil/standart: C++20, mevcut CMake ve Catch2/CTest altyapısı.
- Kapsam ilkesi: Mevcut Core, World, GenerationGraph ve GY-05 sözleşmeleri korunur.

## 1. Amaç

GY-06, GY-05 tarafından üretilen `MacroGeography` örnek kafesini girdi olarak kullanarak her kara örneği için dört mevsime ait deterministik sıcaklık ve yağış alanları üretir; bu alanlardan tekil bir temel biyom sınıfı belirler.

Bu aşamanın çıktısı, daha sonraki ekoloji, habitat, doğal kaynak ve yerleşim sistemlerinin kullanabileceği sürümlü bir `ClimateBiomes` artifact'ıdır.

## 2. Onaylanmış mimari kararlar

1. İklim hesabı deterministik tam sayı/sabit nokta matematiği kullanır. Sıcaklık ve yağış değişkenliği için birbirinden bağımsız, sürümlü RNG alanları kullanılır.
2. İlk biyom kataloğu 12 temel biyomdan oluşur.
3. İlk sürümde ilkbahar, yaz, sonbahar ve kış için dört ayrı sıcaklık ve yağış alanı üretilir.
4. Yağış; deniz kaynaklı nem, denize uzaklık, yükselti, mevsimsel hâkim rüzgâr ve dağların oluşturduğu yağmur gölgesi etkileriyle hesaplanır.

Bu kararlar GY-06'nın ilk artifact ve algoritma sürümünün parçasıdır. Sonraki davranış değişiklikleri konfigürasyon veya algoritma sürümünü artırmalıdır.

## 3. Girdi sözleşmesi ve bağımlılıklar

### 3.1 Girdi

GY-06, GenerationContext içindeki GY-05 `MacroGeography` çıktısını typed output anahtarı üzerinden alır. Girdi en azından şunları sağlar:

- örnek kafes boyutları ve row-major örnek sırası,
- kara/deniz işareti,
- makro yükselti,
- dağ işareti ve dağ kuşağı kimliği,
- drenaj terminali ve havza kimliği,
- WorldBounds ve WorldId,
- üretim seed'i ve üretim metadata'sı.

GY-06 aynı örnek çözünürlüğünü kullanır. Yeni bir iklim raster çözünürlüğü, chunk bağımlılığı veya ikinci bir coğrafya üretimi oluşturmaz.

### 3.2 Bağımlılık sınırı

`eldoria::generation` mevcut şekilde `eldoria::world` üzerine kurulur. GY-06, `eldoria::simulation`, `WorldClock`, `WorldCalendar`, App, SDL veya renderer katmanlarına bağımlı olamaz.

Dört iklim mevsimi, Generation katmanına ait bağımsız ve sabit bir `ClimateSeason` enum'u ile temsil edilir. Takvim entegrasyonu daha sonra Simulation tarafında bir adaptörle yapılır; Generation katmanına Simulation bağımlılığı eklenmez.

### 3.3 Coğrafi koordinat ve ölçek

ADR-0008 fiziksel mesafe veya yükselti birimi tanımlamaz. Bu nedenle GY-06 kilometre, metre, derece veya fiziksel lapse-rate varsayamaz.

İklim hesapları makro kafes üzerinde normalize edilmiş koordinat ve GY-05'in soyut yükselti birimini kullanır. Enlem, örnek satırının kafes yüksekliğine oranından türetilen sabit noktalı normalize değer olarak tanımlanır. Ekvator referans satırı ve kutuplara doğru sıcaklık gradyanı açık konfigürasyon parametreleridir; satır yönü veya coğrafi kuzey/güney varsayımı kod içine gömülmez. İlk varsayılan profil ekvatoru kafesin orta satırına yerleştirir. İleride gerçek dünya ölçeği istenirse bu ayrı bir WorldScale sözleşmesiyle tanımlanır.

## 4. İklim veri modeli

Her makro örnek için her mevsimde şu temel değerler saklanır:

- `temperature`: işaretli sabit noktalı sıcaklık indeksi,
- `precipitation`: işaretsiz sabit noktalı yağış indeksi,
- `aridity`: sıcaklık ve yağıştan deterministik türetilen kuraklık/nemlilik indeksi.

Bunlar fiziksel Celsius veya mm değerleri değildir. Sabit nokta ölçeği, aralıkları, yuvarlama kuralı ve taşma davranışı artifact şemasıyla birlikte belgelenir. Ara hesaplarda kayan nokta kullanılmaz. Tüm çarpma, toplama, bölme ve daraltıcı dönüşümler taşma kontrollü yapılır.

Yıllık ortalama/özet değerler saklanması zorunlu ayrı bir alan değildir; dört mevsimlik alanlardan deterministik olarak türetilebilir. Böylece mevsimsel verinin tek doğruluk kaynağı dört mevsim alanları olur.

## 5. Sıcaklık modeli

Sıcaklık her mevsim ve kara örneği için aşağıdaki bileşenlerden deterministik olarak hesaplanır:

1. **Enlem etkisi:** normalize edilmiş ekvator uzaklığına bağlı temel sıcaklık gradyanı.
2. **Mevsim etkisi:** mevsime özel sıcaklık ofseti; yarımküre/sezon fazı, konfigürasyonda açıkça tanımlanır.
3. **Yükselti etkisi:** GY-05 soyut yükselti farkına uygulanan sabit noktalı lapse katsayısı.
4. **Deterministik varyasyon:** sıcaklık RNG alanından gelen, konfigürasyonla sınırlandırılmış düşük genlikli örnek varyasyonu.

Modelin katsayıları fiziksel birim iddiası taşımaz; iklim indeksi üretir. Aynı girdi, config, seed ve algoritma sürümü aynı sonucu vermelidir.

## 6. Yağış modeli

Yağış her mevsim için ayrı hesaplanır. Modelin bileşenleri:

1. **Deniz nem kaynağı:** deniz örnekleri başlangıç nem kaynağıdır.
2. **Denize uzaklık:** deterministik çok kaynaklı dört-komşulu mesafe yayılımı ile kara örneğinin en yakın deniz örneğine olan makro-adım uzaklığı hesaplanır. Dünya kenarlarından sarma yapılmaz. Deniz içindeki değerler iklim biyomu olarak sınıflandırılmaz.
3. **Mevsimsel hâkim rüzgâr:** her mevsim için konfigürasyonda belirtilen sekiz yönlü (veya durgun) rüzgâr yönü kullanılır. Rüzgâr yönü ve nem taşınım sırası açık ve sürümlüdür.
4. **Yükselti/orografik kaldırma:** rüzgâr yönünde yükselen arazi, taşınan nemin yağışa dönüşmesini artırır. Kullanılan yükselti farkı GY-05 soyut yükselti birimindedir.
5. **Yağmur gölgesi:** dağ/tepe bariyerinden leeward tarafa geçen hava akımının kalan nemi, tanımlı zayıflama katsayısıyla azaltılır. Rüzgâr yönü, bariyer taraması, nem kaybı ve yuvarlama sırası algoritma sözleşmesinde sabitlenir.
6. **Denizden uzaklık ve nem kaybı:** taşınan nem mesafe boyunca sürümlü sabit noktalı zayıflamaya uğrar.
7. **Deterministik varyasyon:** bağımsız yağış RNG alanı, hesaplanan değere sınırlandırılmış varyasyon ekler.

Yağış algoritması örnek kafesi üzerinde tek iş parçacıklı ve sabit sırada çalışır. İlk sürümde gerçek akışkanlar mekaniği, atmosferik hücre simülasyonu, basınç alanları, hidrodinamik, yağışın araziyi aşındırması veya nehir debisi hesaplanmaz.

## 7. RNG ve deterministiklik

İklim rastgeleliği iki bağımsız domain stream ile sınırlandırılır:

- `stage6.climate.temperature.v1`
- `stage6.climate.precipitation.v1`

Her stream yalnızca kendi alanını etkiler. Bir alana yeni RNG tüketimi eklenmesi diğer alanın çıktısını değiştiremez. Örnekler row-major sırada; mevsimler sabit enum sırasıyla işlenir. RNG tüketim sayısı ve sırası algoritma sürümünün parçasıdır.

Biyom sınıflandırması RNG tüketmez; tamamen iklim alanları ve coğrafya girdilerinden türetilir. Global RNG durumu veya yürütme sırasına bağlı rastgelelik yasaktır.

## 8. İlk 12 biyom kataloğu

İlk katalog yalnızca kara örneklerine uygulanır:

1. Tropikal yağmur ormanı
2. Tropikal mevsimsel orman
3. Savan
4. Sıcak çöl
5. Soğuk çöl
6. Ilıman çayır/bozkır
7. Ilıman yaprak döken orman
8. Ilıman iğne yapraklı orman
9. Akdeniz çalılığı ve seyrek ormanı
10. Boreal orman/taiga
11. Tundra
12. Alp biyomu

Biyom sınıflandırması yıllık/mevsimsel sıcaklık ve yağış profillerini, kuraklık indeksini, yükseltiyi ve dağ durumunu kullanır. Her örnek tam olarak bir temel kara biyomu alır. Sınıflandırma eşikleri, karar ağacının öncelik sırası ve eşitlik davranışı açıkça tanımlanır; örtüşen koşullarda ilk eşleşme kazanır. Deniz örnekleri bu kataloğa dahil değildir ve kara biyomu alamaz.

Bataklık/sulak alan, kıyı mangrovu, buz örtüsü, tayga alt türleri ve mikrohabitatlar ilk 12'li kataloğun dışında tutulur. GY-05'in basin/drainage alanları tek başına su tablası veya toprak doygunluğu kanıtlamadığından, ilk sürümde kapalı havza olmak otomatik olarak sulak alan anlamına gelmez. Bu sınıflar ileride ekolojik/habitat verisiyle ele alınabilir.

## 9. GenerationGraph aşamaları

Mevcut GenerationGraph ve GenerationContext yeniden kullanılır. İkinci bir graph, ayrı RNG altyapısı veya global mutable state oluşturulmaz.

Önerilen deterministik DAG:

1. `ClimateInputValidation` — GY-05 artifact, config, örnek sayısı ve sürüm doğrulaması.
2. `ClimateCoordinateField` — normalize enlem ve coğrafi konum girdileri.
3. `OceanDistanceField` — denize uzaklık.
4. `SeasonalTemperatureFields` — dört mevsim sıcaklık alanı.
5. `SeasonalPrecipitationFields` — rüzgâr, nem taşınımı, yükselti ve yağmur gölgesi dahil dört mevsim yağış alanı.
6. `ClimateDerivedIndices` — kuraklık/nemlilik ve sınıflandırma girdileri.
7. `BiomeClassification` — 12 biyomdan deterministik sınıflandırma.
8. `ClimateBiomesValidation` — alan aralıkları, su/kara ayrımı, biyom kapsaması ve tutarlılık kontrolleri.
9. `ClimateBiomesAssembly` — sürümlü artifact ve metadata oluşturma.

Graph'ın gerçek sıralaması mevcut topolojik sıralama kurallarına göre belirlenir; bağımlılık listeleri açık tanımlanır. Bağımsız düğümler mevcut leksikografik tie-break kuralına tabidir.

## 10. Artifact, sürümleme ve hash

Yeni çıktı typed GenerationContext output olarak sunulur. Önerilen tip adı `ClimateBiomes`'tır. Artifact şunları taşır:

- WorldId ve WorldBounds,
- macro grid columns/rows ve GY-05 artifact sürümü/kimliği,
- climate artifact format/schema sürümü,
- climate configuration schema sürümü,
- generator ID/version ve seed metadata,
- her örnek için dört mevsim sıcaklık/yağış/indeks alanları ve biyom enum'u,
- canonical content hash ve generation metadata hash.

Canonical serialization yalnızca sabit genişlikli tamsayılar, açık enum kodları, sabit alan sırası ve little-endian kodlama kullanır. Kayan nokta, struct belleğinin ham kopyası veya platforma bağlı byte düzeni kullanılmaz. Content hash iklim/biyom içeriğini; metadata hash seed, GY-05 girdi kimliği, config ve generator sürümlerini kapsar. Hash, kriptografik güvenlik aracı değil deterministik bütünlük/regresyon parmak izidir.

## 11. Dosya ve hedef düzeni

Mevcut Generation hedefi genişletilir; yeni bağımsız kütüphane veya ikinci generation target açılmaz.

Önerilen başlıklar:
- `include/eldoria/generation/climate_types.hpp`
- `include/eldoria/generation/climate_config.hpp`
- `include/eldoria/generation/biome_types.hpp`
- `include/eldoria/generation/climate_biomes.hpp`

Önerilen kaynaklar:
- `src/generation/climate_biomes.cpp`
- `src/generation/climate_temperature.cpp`
- `src/generation/climate_precipitation.cpp`
- `src/generation/biome_classification.cpp`

Testler:
- `tests/generation/climate_config_tests.cpp`
- `tests/generation/climate_temperature_tests.cpp`
- `tests/generation/climate_precipitation_tests.cpp`
- `tests/generation/biome_classification_tests.cpp`
- `tests/generation/climate_determinism_tests.cpp`
- `tests/generation/climate_biomes_integration_tests.cpp`

İsimler uygulama sırasında mevcut test klasörü ve adlandırma düzeniyle uyumlu hale getirilebilir; bu, mimari sözleşmeyi değiştirmez.

## 12. Test ve kabul ölçütleri

### Fonksiyonel doğrulama
- ekvator-kutup sıcaklık gradyanı, mevsim etkisi ve yükselti etkisi test edilir.
- denizden uzaklık arttıkça nem kaynağı etkisi tanımlı kurala göre azalır.
- rüzgâr yönü değiştiğinde rüzgâr önü/arkası yağış farkı beklenen yönde değişir.
- dağ bariyerinin rüzgâr önü yağışını artırıp leeward tarafı kurutması test edilir.
- her mevsimin ayrı alanı ve ayrı konfigürasyon etkisi doğrulanır.
- 12 biyomun her biri için pozitif fixture ve eşik/sınır fixture'ları bulunur.
- deniz örneğine kara biyomu atanması reddedilir.
- her kara örneği tam olarak bir biyom alır.

### Deterministik doğrulama
- aynı seed, config, GY-05 artifact ve sürümlerde aynı canonical bytes/hash üretilir.
- Ubuntu ve Windows çıktıları golden fixture'larla eşleşir.
- sıcaklık RNG domain'indeki tüketim değişikliği yağış RNG çıktısını değiştirmez; tersi de geçerlidir.
- farklı seed'lerin kontrollü varyasyon ürettiği test edilir.
- taşma, geçersiz eşik, geçersiz rüzgâr yönü ve tutarsız artifact girdileri Diagnostic ile reddedilir.

### Entegrasyon ve kalite
- GY-04 GenerationGraph ve GY-05 MacroGeography regresyon testleri geçer.
- Generation → Simulation bağımlılığı oluşmaz.
- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tümü başarılı olur.
- CTest ve mevcut format/lint kalite kontrolleri başarılı olur.

## 13. Performans ve bellek

GY-05'in 128×64, 512×256 ve 2048×1024 makro profilleri GY-06 benchmark profilleri olarak yeniden kullanılır. İlk hedef tek iş parçacıklı üretimdir. Dört mevsim alanlarının belleği, ara alanlar ve geçici tamponlar dahil ölçülür. Aynı boyutta birden fazla tam kopya tutulmaz; alanlar mümkün olduğunda yerinde oluşturulur veya yeniden kullanılır.

GY-05'in 256 MiB tepe süreç belleği ölçümü GY-06 için otomatik garanti değildir. GY-06'nın dört mevsimlik alanları yeni bellek maliyeti getirir; yeni benchmark sonucu ve kabul bütçesi raporlanmadan eski ölçüm GY-06 başarısı olarak gösterilemez. 4 GiB hedef sistem tasarım kısıtı olarak korunur.

## 14. Kapsam dışı

- gerçek fiziksel birimlere kalibrasyon,
- atmosferik dolaşımın fiziksel simülasyonu,
- okyanus akıntıları ve deniz sıcaklığı,
- hidrodinamik, nehir debisi, erozyon ve taşkın simülasyonu,
- toprak türü, bitki örtüsü ve habitat üretimi,
- sulak alan ve mikroklima alt türlerinin kesin ekolojik modellenmesi,
- WorldCalendar/WorldClock ile doğrudan bağımlılık,
- paralel üretim, streaming ve renderer entegrasyonu.

## 15. Aşama geçişi

GY-06 uygulaması `feature/climate-biomes` dalında tamamlanmış ve Gate 0–6 kabul ölçütleri kanıtlanmıştır. Uygulama ve kapanış kanıtları [GY-06 Kabul Kaydı](stage-6-climate-biomes-acceptance.md) içinde yer alır.

Bu belge mimari referans olmaya devam eder. Kabul edilen mimari sözleşme değiştirilmemiştir; gelecekte algoritma veya artifact davranışını etkileyen bir değişiklik gerekirse ilgili ADR ve sürümleme kuralları önce ele alınmalıdır.

## 16. İlgili kayıtlar

- [Geliştirme Yol Haritası](../roadmap/development-roadmap.md)
- [ADR-0008 — Makro Coğrafya Sözleşmeleri](../decisions/ADR-0008-macro-geography-contracts.md)
- [ADR-0009 — İklim ve Biyom Üretim Sözleşmesi](../decisions/ADR-0009-climate-biome-generation.md)
- [GY-05 Makro Coğrafya Kabul Kaydı](stage-5-macro-geography-acceptance.md)
- [GY-06 İklim ve Biyomlar Kabul Kaydı](stage-6-climate-biomes-acceptance.md)
- [Prosedürel Üretim Çekirdeği Uygulama Kaydı](procedural-generation-core-implementation.md)
