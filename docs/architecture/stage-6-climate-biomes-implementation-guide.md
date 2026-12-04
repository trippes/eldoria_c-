# GY-06 — Uygulama Talimatları

- Aşama: GY-06 — İklim ve Biyomlar
- Durum: Uygulama tamamlandı ve kabul edildi (2026-12-04); aşağıdaki talimatlar uygulama/kapanış referansıdır.
- Mimari referans dalı: `docs/foundation`
- Kod çalışma dalı: `feature/climate-biomes`
- Ana mimari plan: [stage-6-climate-biomes-plan.md](stage-6-climate-biomes-plan.md)
- Mimari karar kaydı: [ADR-0009](../decisions/ADR-0009-climate-biome-generation.md)
- Ön koşul: GY-05 Makro Coğrafya tamamlanmış ve kabul edilmiş olmalıdır.

## 1. Değişmez çalışma kuralları

1. Kod değişiklikleri yalnızca `feature/climate-biomes` dalında yapılır.
2. Mimari plan, teorik belgeler, ADR ve yol haritası kayıtları yalnızca `docs/foundation` dalında tutulur. Kod dalına `docs/` klasörü taşınmaz.
3. `main` dalına yazılmaz; başka dala checkout yapılmaz; yeni dal açılmaz; merge, rebase, force-push yapılmaz.
4. Başlangıçta çalışma dalı, HEAD, çalışma ağacı, mevcut test ve CI durumu doğrulanır. Kullanıcının mevcut değişiklikleri korunur; temiz olmayan çalışma ağacı varsa değişiklikler incelenmeden üzerine yazılmaz.
5. GY-05 ve daha önce tamamlanmış sistemler kanıt olmadan yeniden yazılmaz. Gerekli uyarlama küçük ve geriye uyumlu tutulur.
6. Aşamalar sıralıdır. Bir aşamanın kabul ölçütleri sağlanmadan sonraki aşamaya geçilmez. Her aşama tek bütünleşik teslimat olarak ele alınır; yapay alt-aşamalara bölünmez.
7. Mimari sözleşmeyi etkileyen değişiklik önce kullanıcıya açıklanır ve ADR/plan güncellenmeden uygulanmaz.
8. Uygulama sırasında kod, test, CMake ve CI değişiklikleri dışında kapsam genişletilmez.

## 2. Başlangıç denetimi — kod yazmadan önce

- GitHub üzerinde `feature/climate-biomes` dalının aktif hedef olduğunu doğrula.
- Dalın GY-05 tamamlanmış kaynak kodunu içerdiğini doğrula.
- `docs/` klasörünün kod dalında bulunmadığını doğrula; ekleme.
- GY-05 `MacroGeography` header/source, GenerationContext, GenerationGraph, domain RNG, hash/serialization, CMake ve test düzenini oku.
- Mevcut workflow dosyalarını ve CMake preset/toolchain yapılandırmasını incele.
- GY-05 golden fixture'larını, testlerini ve benchmark profilini kaydet.
- Mevcut durum raporunu çıkar: mevcut hedefler, dosyalar, bağımlılıklar, test komutları, CI matrisleri ve bilinen kısıtlar.
- Kod yazmadan önce bu denetim bulgularını kullanıcıya kısa raporla; onay alınmış uygulama görevi kapsamında devam et.

## 3. Teknik uygulama sözleşmesi

### 3.1 Girdi ve mimari sınırlar

- GY-05 `MacroGeography` çıktısını mevcut typed `GenerationContext` mekanizmasıyla tüket.
- Aynı macro grid, row-major örnek sırası ve WorldBounds kullanılır.
- Yeni generation graph, yeni global RNG, ikinci world/geography üretimi veya paralel pipeline oluşturma.
- Generation katmanı Simulation, WorldClock, WorldCalendar, App, SDL veya renderer'a bağımlı olamaz.
- Generation'a ait `ClimateSeason` enum'u kullan; takvim adaptörünü bu aşamaya dahil etme.

### 3.2 Sayısal temsil

- Deterministik tamsayı/sabit nokta matematiği kullan.
- Sabit nokta ölçeğini, signedness, aralık, yuvarlama ve taşma kurallarını tip/başlık belgelerinde açıkla.
- GY-05 yükseltisi soyut birimdir; fiziksel lapse-rate, metre, kilometre, Celsius veya mm varsayma.
- Normalize enlem/konum tanımında ekvator referansı ve satır yönü açıkça konfigüre edilir; gizli kuzey/güney varsayımı yapma.
- Her ara işlemde taşma denetimi uygula; sessiz wraparound ve tanımsız signed overflow yasaktır.
- Canonical artifact serialization'ında floating point ve struct raw-memory dump kullanma.

### 3.3 Bağımsız RNG alanları

Aşağıdaki domain adlarını aynen kullan:
- `stage6.climate.temperature.v1`
- `stage6.climate.precipitation.v1`

Sıcaklık RNG tüketimi yağış alanını, yağış RNG tüketimi sıcaklık alanını etkileyemez. RNG tüketim sırası örnek ve mevsim sırasına göre sabitlenir ve test edilir. Biyom sınıflandırması RNG kullanmaz.

### 3.4 Dört mevsim

- İlkbahar, yaz, sonbahar, kış için ayrı sıcaklık ve yağış alanları üret.
- Mevsim sırası enum ve canonical serialization içinde sabit olmalı.
- Her mevsimin hâkim rüzgârı ayrı config parametresi olmalı.
- Dört mevsim alanlarını sonradan yıllık ortalamaya indirip asıl mevsimsel veriyi kaybetme.

### 3.5 Yağış

- Deniz nem kaynağı ve denize uzaklık hesapla.
- Uzaklık hesabının komşuluk, sınır ve tie-break davranışını açıkça sabitle.
- Mevsimsel hâkim rüzgârı, yükselti/orografik kaldırmayı ve leeward yağmur gölgesini uygula.
- Rüzgâr yönü kodlaması, nem taşıma sırası, bariyer taraması, nem kaybı ve yuvarlama sırası dokümante ve test edilmiş olmalı.
- Dünya kenarlarında wraparound varsayma.
- Akışkanlar mekaniği veya atmosfer simülasyonu kapsamına girme.

### 3.6 Biyomlar

İlk katalog tam olarak 12 temel kara biyomudur:
1. Tropical rainforest
2. Tropical seasonal forest
3. Savanna
4. Hot desert
5. Cold desert
6. Temperate grassland/steppe
7. Temperate deciduous forest
8. Temperate coniferous forest
9. Mediterranean woodland/shrubland
10. Boreal forest/taiga
11. Tundra
12. Alpine

- Her kara örneği tam olarak bir biyom alır.
- Deniz örneği hiçbir kara biyomu alamaz.
- Sınıflandırma eşikleri, karar önceliği ve eşitlik davranışı açık ve test edilebilir olmalı.
- Kapalı havza tek başına sulak alan sayılmaz.
- İlk sürümde mangrov, sulak alan, buz örtüsü ve mikrohabitat ekleme.

## 4. Uygulama sırası ve geçiş kapıları

### Kapı 0 — Başlangıç ve mevcut durum doğrulaması
Çıktı: dal/HEAD/çalışma ağacı raporu, mevcut mimari ve test envanteri.
Geçiş: doğru dal ve GY-05 tabanı doğrulanmadan kod değişikliği yok.

### Kapı 1 — Veri tipleri ve konfigürasyon
Çıktı: ClimateSeason, ClimateConfig, sabit nokta tipleri, biome enum/catalog, ClimateBiomes artifact veri yapısı.
Test: config doğrulama, aralıklar, enum kararlılığı, geçersiz değerler, taşma sınırları.
Geçiş: veri sözleşmeleri ve serialization alanları açık, testli ve ADR-0009 ile uyumlu.

### Kapı 2 — Coğrafi yardımcı alanlar ve sıcaklık
Çıktı: normalize koordinat/enlem alanı, denize uzaklık alanı, dört mevsim sıcaklık alanları.
Test: ekvator-kutup gradyanı, mevsim farkları, yükselti etkisi, sınır davranışı, deterministik tekrar.
Geçiş: sabit fixture'lar ve taşma testleri geçer.

### Kapı 3 — Yağış ve yağmur gölgesi
Çıktı: dört mevsim yağış alanları, mevsimsel rüzgâr, deniz nemi, orografik kaldırma ve leeward kuruma.
Test: denizden uzaklaşma, rüzgâr yönü tersine çevrildiğinde beklenen değişim, dağ önü/arkası farkı, deniz kaynağı yokluğu ve kenar davranışı.
Geçiş: her etki izole fixture ile doğrulanır; bağımsız yağış RNG alanı korunur.

### Kapı 4 — İklim türetilmiş indeksleri ve biyom sınıflandırması
Çıktı: kuraklık/nemlilik indeksleri ve 12 biyom için deterministik karar ağacı.
Test: her biyom için pozitif fixture, eşik-altı/eşik/eşik-üstü sınırları, öncelik çatışmaları, deniz örnekleri.
Geçiş: her kara örneği bir ve yalnızca bir biyom alır; deniz örnekleri sınıflandırma dışı kalır.

### Kapı 5 — Artifact, hash ve GenerationGraph entegrasyonu
Çıktı: GY-06 graph aşamaları, typed output, canonical serialization, content/metadata hash.
Test: aynı girdide aynı byte/hash, metadata değişiminde metadata hash davranışı, bozuk artifact reddi, GY-05 geriye dönük regresyon.
Geçiş: canonical format sürümlü, golden fixture'lar mevcut ve cross-platform doğrulamaya hazır.

### Kapı 6 — Performans, bellek, CI ve kapanış
Çıktı: benchmark, bellek ölçümü, CI ve test raporu, kod/teknik dokümantasyon güncellemesi için kapanış kanıtları.
Test: GY-05'in 128×64, 512×256, 2048×1024 profilleri; 4 CI kombinasyonu; CTest; format ve static analysis.
Geçiş: bütün zorunlu CI işleri başarılı; performans ve bellek gerçek ölçümle raporlanmış; kabul ölçütlerinin tümü kanıtlanmış.

## 5. Test, kalite ve CI

- Mevcut Catch2/CTest yapısını genişlet; ikinci test framework ekleme.
- Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug ve Windows MSYS2 UCRT64 Release CI kombinasyonlarını doğrula.
- Mevcut GitHub Actions workflow'larını incele; eksikse gereken işleri en küçük değişiklikle ekle.
- `clang-format` kontrolü ve `clang-tidy` analizi etkin değilse ekle veya ortam/araç bulunmama gerekçesini ve mevcut durumu açıkça raporla. Kontrolün gerçekten çalışmadığı halde etkinmiş gibi gösterme.
- Ruff Python lint aracıdır; bu C++ aşamasında yeni bir Ruff kontrolü ekleme.
- Yeni testler yanında GY-04 GenerationGraph ve GY-05 MacroGeography testlerini de çalıştır.
- Golden fixture'lar ve canonical hash sonuçları Windows/Ubuntu arasında karşılaştırılır.
- Benchmark ölçümü testten ayrı raporlanır; süre ve tepe bellek tahmin edilmez veya uydurulmaz.

## 6. Önerilen dosya yerleşimi

Mevcut repo adlandırmasıyla çakışma kontrolü yaparak aşağıdaki düzeni uygula:

Headers:
- `include/eldoria/generation/climate_types.hpp`
- `include/eldoria/generation/climate_config.hpp`
- `include/eldoria/generation/biome_types.hpp`
- `include/eldoria/generation/climate_biomes.hpp`

Sources:
- `src/generation/climate_biomes.cpp`
- `src/generation/climate_temperature.cpp`
- `src/generation/climate_precipitation.cpp`
- `src/generation/biome_classification.cpp`

Tests:
- `tests/generation/climate_config_tests.cpp`
- `tests/generation/climate_temperature_tests.cpp`
- `tests/generation/climate_precipitation_tests.cpp`
- `tests/generation/biome_classification_tests.cpp`
- `tests/generation/climate_determinism_tests.cpp`
- `tests/generation/climate_biomes_integration_tests.cpp`

Bu liste mevcut repo düzeniyle çelişirse mevcut düzeni koru ve gerekçeyi raporla.

## 7. Araç ve uzman iş bölümü

- **GitHub:** yalnızca `feature/climate-biomes` dalındaki dosyaları incele/değiştir; PR/branch/merge politikası kullanıcı talimatı olmadan değiştirilmez. Commit öncesi diff ve status denetimi yap.
- **Context7:** C++20, CMake, Catch2, clang-format ve clang-tidy için resmi/güncel dokümantasyonu doğrula. Önce kütüphane kimliğini çöz, sonra ilgili dar kapsamlı dokümanı sorgula. Doküman bilgisini repo kodunun gerçek durumunun yerine koyma.
- **Superpowers:** mimari uyum, deterministiklik, RNG yalıtımı, bağımlılık yönü, test kapsamı ve kapsam taşması için bağımsız denetim yap. Bu araç mevcut değilse rolü manuel checklist ile karşıla; kullanılmış gibi raporlama.
- **GitHub Actions:** mevcut workflow'ları esas al; dört zorunlu CI kombinasyonunu çalıştır ve sonuç bağlantılarını raporla.

## 8. Teslimat ve raporlama

Her geçiş kapısında şu bilgileri raporla:
- değişen dosyalar ve nedenleri,
- uygulanan sözleşme,
- eklenen testler ve çalıştırılan komutlar,
- gerçek test/CI sonuçları,
- açık kalan riskler veya engeller,
- sonraki kapıya geçiş için kabul ölçütlerinin durumu.

Son teslimatta:
- GY-06 kodu ve testleri,
- canonical golden fixture/hash kanıtları,
- benchmark ve bellek raporu,
- dört CI işinin sonuçları,
- mimari plana uyum denetimi,
- kapanış raporu hazırlanır.

Kod dalında `docs/` klasörü oluşturulmaz. Kapanış ve teorik belge güncellemeleri ayrı olarak `docs/foundation` dalında yapılır. Kullanıcı açıkça istemedikçe otomatik merge veya başka dala aktarım yapılmaz.


## 9. Uygulama kapanışı

GY-06 Gate 0–6 sıralı olarak tamamlandı. Son uygulama kodu `feature/climate-biomes` dalındadır; kod dalında `docs/` klasörü oluşturulmadı. Typed `GenerationContext` girdisi/çıktısı, canonical artifact/hash, 12 biyom, dört mevsim alanları ve bağımsız RNG domain'leri mimari sözleşmeyle uyumludur.

Nihai GitHub Actions run #444 tüm dört derleme/test yapılandırmasını ve C++ kalite işini başarıyla tamamladı. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release yapılandırmalarının her birinde 267/267 CTest geçti. `clang-format` ve `clang-tidy` kontrollerinin gerçek kapsamı ve benchmark ölçümleri kapanış kaydında açıkça belirtilmiştir.

- [GY-06 Kabul Kaydı](stage-6-climate-biomes-acceptance.md)
- [Nihai dört yapılandırma CI](https://github.com/trippes/eldoria_c-/actions/runs/47354079996)

Bu güncelleme uygulama durumunu kaydeder; ADR-0009 veya GY-06 mimari sözleşmesini değiştirmez.
