# Eldoria — Geliştirme Yol Haritası

- Durum: Genel yol haritası; GY-01, GY-02, GY-02B, GY-03, GY-04, GY-05 ve GY-06 tamamlandı.
- Sürüm: 0.2

> **Güncel durum notu (2026-12-07):** GY-02B–GY-08 arasındaki çalışmaların mevcut durumları ilgili kabul ve kapanış kayıtlarında açıklanır. GY-08, kullanıcı kararıyla mevcut kapsamı bakımından şimdilik kapatılmıştır; bu idari kapanış açık teknik kalite/performance kapılarının geçtiği veya resmî teknik kabul verildiği anlamına gelmez. GY-06'nın iklim/biyom veri modeli, algoritma ve RNG sözleşmeleri [GY-06 Mimari Planı](../architecture/stage-6-climate-biomes-plan.md) ile [ADR-0009](../decisions/ADR-0009-climate-biome-generation.md); uygulama kanıtları [GY-06 Kabul Kaydı](../architecture/stage-6-climate-biomes-acceptance.md) içinde tutulur. GY-02B'nin kanonik mimari kaydı [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md); GY-03'ün adresleme sözleşmesi [Bölgesel Dünya Koordinatları ve Adresleme](../architecture/regional-world-addressing.md) ve [ADR-0007](../decisions/ADR-0007-world-grid-addressing.md); GY-04'ün uygulama kapsamı, kabul kanıtları ve sınırları [Prosedürel Üretim Çekirdeği Uygulama Kaydı](../architecture/procedural-generation-core-implementation.md) içindedir. Aşağıdaki tamamlanmış aşamaların kapsam ve kabul maddeleri tarihsel kayıt niteliğindedir; açık iş listesi değildir.

## Geliştirme ilkeleri

- Dünya, oyuncudan önce geliştirilir.
- Her aşama ölçülebilir bir çıktı üretir.
- Bir aşama, kendi otomatik testleri ve kabul koşulları sağlanmadan tamamlanmış sayılmaz.
- Görsel altyapı simülasyonla paralel ilerler; ilk hedefi teknik gözlem ve doğrulamadır.
- Python tabanlı önceki Eldoria çalışmaları tasarım ve davranış referansıdır; yeni C++ projesine doğrudan kod veya mimari kopyalanmaz.
- Eldoria Engine ayrı bir projedir; bu depo onunla karıştırılmaz.

## GY-00 — Mimari ve teknik standartlar (TARİHSEL BAŞLANGIÇ KAYDI)

> GY-00, projenin ilk mimari yönünü ve belge setini oluşturmak için kullanılan başlangıç kaydıdır; güncel yol haritasında bekleyen veya ayrıca yürütülecek bir uygulama aşaması değildir. Bu bölümdeki çıktılar ve kabul maddeleri, proje yönetişiminin tarihsel başlangıç bağlamını korumak amacıyla tutulur.

Tarihsel çıktılar:
- mimari tasarım belgesi,
- teknik standartlar,
- mimari karar kayıtları,
- modül bağımlılık kuralları,
- aşamalı yol haritası.

Tarihsel kabul ölçütleri:
- temel kararların kayıt altına alınması,
- açık kararların listelenmesi,
- ilk uygulama aşamasının sınırlarının tanımlanması.

## Dünya oturumu ve senaryo kapsamı

Aynı dünya altyapısı üç başlangıç biçimini destekleyecektir:

1. Her yeni kayıt için bağımsız prosedürel dünya.
2. Birden fazla bağımsız kaydın kullanabileceği ortak/sabit dünya tanımı.
3. Önceden hazırlanmış dünya ve başlangıç koşullarına sahip özel senaryo.

Bu destek, ilk dünya üretim prototipinde World Definition ile World Instance/Save Game ayrımının doğrulanmasını gerektirir. Çok oyunculu ortak canlı dünya bu kapsamda değildir.

## GY-01 — Proje iskeleti ve geliştirme altyapısı (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** Minimal `eldoria_app` hedefi, `.clang-format` ve `.clang-tidy` yapılandırmaları eklendi; README kullanım notları güncellendi. GitHub Actions üzerinde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release yapılandırmalarının configure, build ve CTest adımları başarılıdır. [CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47071052924).

Kapsam:
- CMake tabanlı C++20 proje iskeleti,
- derleyici ve araç zinciri doğrulaması,
- temel uygulama hedefi,
- Catch2 test hedefi,
- clang-format ve clang-tidy yapılandırması,
- ilk CI iş akışı,
- bağımlılık yönetimi ve build klasörü düzeni.

Kabul:
- temiz checkout üzerinden belgelenmiş komutlarla derleme yapılabilmeli,
- test hedefi çalışmalı,
- Debug ve Release yapılandırmaları doğrulanmalı,
- CI aynı temel kontrolleri çalıştırmalıdır.

## GY-02 — Core temeli (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** Kod ve mimari belgelendirme tamamlandı. Son kod commit'i `3ce2277` üzerinde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tamamı başarılı oldu. CMake yapılandırma, derleme ve otomatik test adımları dört işte de geçti. [Son CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47077238101).

Kapsam ve uygulama:
- Ortak 64 bit StrongId türü; ActorId, ActionId ve EventId için geriye dönük uyumlu kullanım.
- Genel integral toplama, çıkarma, çarpma ve daraltıcı dönüşüm için taşma kontrollü yardımcılar.
- Floating-point Vector2 temel matematiği; dünya koordinatı, grid, fizik veya çarpışma sistemi kapsam dışıdır.
- PCG32 algoritması Core katmanına taşındı; pcg32-xsh-rr-v1 sürümü, durum devamlılığı ve Simulation uyumluluk adları korundu.
- Mevcut WorldTick ve MonotonicClock soyutlamaları korundu; WorldClock ilerletme yetkisi ve zaman çekirdeği değişmezleri değiştirilmedi.
- Ortak Error, Diagnostic ve Result sözleşmeleri eklendi; mevcut modül sonuçları topluca dönüştürülmedi.
- Core'a bağımlı olmayan bağımsız eldoria_core_tests hedefi eklendi.

Kabul:
- Core, Simulation ve App katmanlarına bağımlı olmamalıdır.
- ActorId, ActionId ve EventId farklı güçlü türler olmalı; mevcut kullanım biçimleri korunmalıdır.
- İşaretli/işaretsiz aritmetik ve dönüşüm sınırları çıktı değerini bozmadan reddedilmelidir.
- Vector2, Result, Diagnostic ve RNG devamlılığı otomatik testlerle doğrulanmalıdır.
- Mevcut zaman çekirdeği ve simülasyon testleri gerileme olmadan geçmelidir.
- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tamamı başarılı olmalıdır.

Ayrıntılı sözleşmeler: [Core Foundation mimari belgesi](../architecture/core-foundation.md).

## GY-02B — Dünya zamanı ve takvim temeli (TAMAMLANDI — 2026-12-02)

**Durum: TAMAMLANDI.** Bu aşama Core zaman türlerinden sonra, dünya üretimi ve canlı simülasyon sistemlerinden önce yürütülmüştür. Aşağıdaki kapsam ve kabul maddeleri tamamlanan çalışmanın tarihsel kapsam kaydıdır.

Kapsam:
- `WorldTick` ve `WorldClock`,
- monoton gerçek zaman adaptörü,
- 60 Hz sabit simülasyon adımı ve carry accumulator,
- pause sözleşmesi,
- World Definition'a bağlı `WorldCalendar`,
- deterministik `SimulationScheduler`,
- temel `ActionSystem` zaman sözleşmesi,
- kontrollü `TimeSkipController` prototipi,
- zaman ve aksiyon durumlarının kayıt sözleşmesi.

Kabul:
- 60 gerçek saniye 3.600 tick üretmeli,
- render FPS değişiminde zaman doğruluğu korunmalı,
- biriken süre kaybolmamalı,
- pause ve uygulama kapalıyken dünya zamanı ilerlememeli,
- farklı takvim tanımları aynı WorldTick altyapısını kullanmalı,
- zaman atlaması olayları işlemeli ve kritik olayda kesilebilmeli,
- aksiyonlar dünya saatini değiştirmeden ilerlemeli,
- olay ve aksiyonlar kayıt/yükleme testleriyle doğrulanmalıdır.

GY-02B kapatılmıştır. Ekonomi, ekoloji, NPC faaliyetleri ve uzun süreli dünya simülasyonları kendi zaman mekanizmalarını geliştirmemeli; ortak WorldClock ve zaman sözleşmelerini kullanmalıdır.

## GY-03 — Bölgesel dünya koordinatları ve adresleme (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** Aşama, tek ve bütünleşik geliştirme çalışması olarak tamamlandı. Önce Core kimlik ve matematik altyapısı denetlendi; çalışan Core API'leri gerekçesiz değiştirilmeden adresleme sistemi bu altyapının üzerine kuruldu. Coğrafi kimlikler, ebeveyn-çocuk sahipliği, sonlu dünya sınırları ve chunk adresleme sözleşmeleri uygulandı. Son kod commit'i `e654c82c5ae975d36848ad17a67fbfc5abc64b62` üzerinde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release olmak üzere dört zorunlu CI işi başarılıdır. [GY-03 son CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47084973766).

Kapsam ve uygulama:
- World, Continent, GeographicRegion, LocalArea ve Chunk için ayrı güçlü kimlikler.
- Dünya-yerel işaretli grid koordinatları ve chunk/local adres dönüşümleri.
- Negatif koordinatların matematiksel floor bölmesiyle deterministik adreslenmesi.
- Sekiz yönlü chunk komşuluğu ve taşma güvenliği.
- Sonlu WorldBounds ve dünya sınırında wrap yapmayan komşuluk kontrolü.
- Açık ebeveyn kimliği taşıyan coğrafi kayıt türleri.
- Ebeveyn kimliği ve çocuk sınır kapsaması doğrulaması.
- Aynı ebeveyne bağlı kardeş alanların örtüşmeme kuralı.
- LocalArea ve dünya sınırlarının chunk ölçülerine hizalanması; chunk'ın tek LocalArea'ya ait olması.
- Bağımsız otomatik testler ve dört zorunlu CI yapılandırması.

Kabul:
- Mevcut Core kimlik ve matematik API'leri gerekçesiz değiştirilmedi.
- Coğrafi kimlik türleri birbirine karışmayacak şekilde ayrı StrongId türleri olarak tanımlandı.
- Pozitif/negatif koordinat adres dönüşümleri ve sınır/taşma durumları test edildi.
- Chunk komşuluğu deterministik; taşma ve dünya dışı komşuluk sorguları hata döndürüyor.
- Her çocuk kayıt doğrudan ebeveyn kimliğini taşıyor; çocuk sınırları ebeveyn içinde kalıyor.
- Kardeş alanların örtüşmesi reddediliyor; ortak kenara izin veriliyor.
- ChunkId ve ChunkAddress ayrı kavramlar olarak korunuyor.
- Core ve zaman çekirdeği regresyon testleri dört CI yapılandırmasında geçti.

Tasarım kararı: [ADR-0007 — Dünya Yerel Grid Adresleme](../decisions/ADR-0007-world-grid-addressing.md). Teknik sözleşme: [Bölgesel Dünya Koordinatları ve Adresleme](../architecture/regional-world-addressing.md).

## GY-04 — Prosedürel üretim çekirdeği (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** GY-04, `feature/procedural-generation-core` dalında tek ve bütünleşik çalışma olarak tamamlandı. Seed/alt akış türetme politikası, Generation Configuration ve sürümleme, üretim aşaması/context/output sözleşmeleri, deterministik üretim grafiği ve World Instance metadata zarfı uygulandı. Mevcut Core, World ve zaman çekirdeği altyapısı korunarak bağımsız `eldoria::generation` CMake hedefi ve Catch2 testleri eklendi.

Kapsam ve uygulama:
- `eldoria-fnv1a64-splitmix64-v1` sürümlü seed/stream türetme; alan akışlarının yürütme sırası ve RNG tüketiminden bağımsızlığı.
- Sürümlü Generation Configuration; World Definition, Generation Configuration ve World Instance ayrımı.
- Kararlı kimlik, açık bağımlılık, typed artifact ve diagnostic sözleşmelerine sahip GenerationStage/context altyapısı.
- Bağımlılık doğrulaması, cycle/duplicate/missing dependency reddi, Kahn topolojik sıralaması ve leksikografik tie-break kullanan deterministik, tek iş parçacıklı graph.
- Fail-fast hata davranışı, farklı seed sonuçları, seed tekrarlanabilirliği, yapılandırma ve graph doğrulaması için testler.
- Bağımsız Generation kütüphanesi ve test hedefi; Core/World ve zaman çekirdeği regresyon kapsamı.

Kabul ve doğrulama:
- Aynı sürüm ve girdiler için deterministik sonuç/akış davranışı; farklı seed'ler için kontrollü farklılık test edildi.
- Generation aşamaları bağımsız test edilebilir; graph hataları bağlamlı Diagnostic ile raporlanır.
- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI işlerinin tamamı başarılı; her yapılandırmada 212/212 CTest geçti.
- Doğrulanan commit: `ece9ed4d4fe3738bc536f162a260b69d46f3ad69`.
- [GY-04 dört yapılandırma CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47118837374).
- Ayrıntılı uygulama kaydı: [Prosedürel Üretim Çekirdeği](../architecture/procedural-generation-core-implementation.md).

Bilinen sınırlar: Bu aşama kıta/dağ/deniz şekli, iklim, biyom, ekoloji, yerleşim veya canlı dünya içeriği üretmez. Paralel graph yürütümü, streaming ve cache de kapsam dışıdır; bunlar sonraki tasarım ve performans gereksinimlerine göre ele alınacaktır.

## GY-05 — Kıtalar ve büyük ölçekli coğrafya (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI ve kabul edildi.** GY-05, `feature/procedural-generation-core` dalında mevcut GY-04 GenerationGraph ve deterministik RNG altyapısı üzerine entegre edildi. Dokuz aşamalı üretim DAG'i; makro alan bölümlendirme, kara/deniz alanı, kara kütlesi sınıflandırması, makro yükselti, dağ kuşakları, drenaj/havzalar, doğrulama ve artifact birleştirmeyi kapsar. Önceki Core, adresleme, GenerationGraph ve WorldClock sözleşmeleri değiştirilmedi.

**Doğrulama:** Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release olmak üzere dört CI yapılandırmasının her birinde 226/226 CTest başarılıdır. Üç benchmark profili için çapraz-platform canonical content/metadata hash fixture'ları doğrulandı; yedi seed'lik regresyon korpusu ve 256 MiB bellek sınırı geçti. Kullanıcının fiziksel 4 GiB sisteminde doğrudan benchmark henüz yapılmamıştır.

- [GY-05 kabul kaydı](../architecture/stage-5-macro-geography-acceptance.md)
- [GY-05 kapanış raporu](../architecture/stage-5-macro-geography-closure-report.md)
- [ADR-0008 — Makro coğrafya sözleşmeleri](../decisions/ADR-0008-macro-geography-contracts.md)
- [Dört yapılandırma CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47139170997)

Kapsam sınırları: kıta AABB zarfları kesin poligon değildir; iklim, biyom, ekoloji, kaynaklar, yerleşimler, hidrodinamik, streaming ve paralel üretim bu aşamada uygulanmamıştır.

## GY-06 — İklim ve biyomlar (TAMAMLANDI VE KABUL EDİLDİ — 2026-12-04)

**Durum: TAMAMLANDI.** GY-06, `feature/climate-biomes` dalında GY-05 `MacroGeography` girdisi üzerine uygulandı. Deterministik sabit nokta iklim matematiği, bağımsız sıcaklık/yağış RNG domain'leri, dört mevsimin ayrı alanları, deniz nemi/denize uzaklık/yükselti/mevsimsel hâkim rüzgâr/orografik kaldırma/yağmur gölgesi modeli ve 12 temel biyom kataloğu kabul edilen mimari sözleşmeye uygun biçimde tamamlandı. `ClimateBiomes` sürümlü artifact'i canonical serialization, content hash ve metadata hash ile GenerationGraph/GenerationContext akışına entegre edildi.

**Doğrulama:** Nihai CI run #444 tüm dört yapılandırmada başarılıdır: Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release. Her yapılandırmada 267/267 CTest geçti; `clang-format` ve `clang-tidy` kalite işi de başarılıdır. Üç benchmark profili dört yapılandırmada ölçülmüştür. 2048×1024 profilde tepe süreç belleği yaklaşık 533–556 MiB aralığındadır; süre ve bellek tabloları kabul kaydında yer alır. Kullanıcının fiziksel 4 GiB hedef makinesinde doğrudan benchmark henüz yapılmamıştır.

- [GY-06 Mimari Planı](../architecture/stage-6-climate-biomes-plan.md)
- [GY-06 Uygulama Talimatları](../architecture/stage-6-climate-biomes-implementation-guide.md)
- [GY-06 Kabul Kaydı ve benchmark sonuçları](../architecture/stage-6-climate-biomes-acceptance.md)
- [ADR-0009 — İklim ve Biyom Üretim Sözleşmesi](../decisions/ADR-0009-climate-biome-generation.md)
- [Dört yapılandırma nihai CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47354079996)

## GY-07 — Ekoloji ve canlı sistemlerinin temeli (TAMAMLANDI VE KABUL EDİLDİ — 2026-12-04)

**Durum: TAMAMLANDI.** Uygulama `feature/ekoloji-ve-canli-sistemleri` dalında kabul edilmiştir. Bitki toplulukları ve hayvan popülasyonları makro çözünürlükte; deterministik tür kataloğu, günlük WorldClock tabanlı ekolojik geçişler, mevsimsel habitat yeniden değerlendirmesi, komşu hücre hareketi ve snapshot/persistence entegrasyonu tamamlandı.

**Kanıt:** [GY-07 uygulama/kabul kaydı](../architecture/stage-7-ecology-living-systems-implementation-acceptance.md) ve [nihai CI run #47500976301](https://github.com/trippes/eldoria_c-/actions/runs/47500976301). Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release, format/static-analysis ve benchmark işleri başarılıdır. Büyük profilde ölçülen tepe RSS 2.82 GiB; 4 GiB hedef için marjın dar olduğu kabul raporunda kaydedilmiştir.

GY-07 kapatılmıştır; aşağıdaki kapsam tarihsel kayıt niteliğindedir, açık iş listesi değildir.

## GY-08 — Kaynaklar ve doğal döngüler (KAPSAM ŞİMDİLİK KAPATILDI — 2026-12-07)

**Durum:** GY-08 uygulama çalışması, kullanıcının 2026-12-07 tarihli kararıyla mevcut kapsamı bakımından şimdilik kapatılmıştır. Bu, açık kalite/performance kapılarının başarılı olduğu veya resmî teknik kabul verildiği anlamına gelmez. Açık kapılar GY-09 sırasında toplu denetim ve planlama kapsamında yeniden ele alınacaktır.

**Uygulanan kapsamın kaydı:** Evrensel 48 türlük katalog; 34 etkin biyolojik olmayan kaynak sağlayıcısı; GY-05 MacroGeography ve GY-06 ClimateBiomes girdileriyle deterministik dağılım; stok/kapasite ve günlük ledger; canonical serialization/hash; SaveGame SnapshotParticipant köprüsü; SimulationPipeline günlük geçişi ve time-skip catch-up; GY-07 EcologyState için salt-okunur biyokütle projection'ı; deterministik günlük su sağlayıcısı. Ayrıntılı uygulama envanteri ve kanıt sınırları [GY-08 Kabul Kaydı](../architecture/stage-8-natural-resources-cycles-acceptance.md) içindedir.

**Kapanış ve devir kayıtları:**
- [GY-08 Bağlayıcı Teknik Sözleşmesi](../architecture/stage-8-natural-resources-cycles-contract.md)
- [GY-08 Evrensel Doğal Kaynak Kataloğu v1.0](../architecture/stage-8-universal-resource-catalog-v1.md)
- [GY-08 Kabul ve Uygulama Kanıt Kaydı](../architecture/stage-8-natural-resources-cycles-acceptance.md)
- [GY-08 Kapanış Raporu](../architecture/stage-8-natural-resources-cycles-closure-report.md)

**Açık teknik kalite/performance kapıları:** Son kaydedilmiş CI run #590'da dört platform yapılandırmasının build ve CTest işleri başarılıdır; clang-format başarısız olduğu için clang-tidy çalışmamıştır. Benchmark işleri atlanmış; Small/Medium/Large ölçümleri, benchmark raporları ve 4 GiB peak RSS kanıtı elde edilmemiştir. Bu sonuçlar kabul kaydında commit ve run kapsamıyla sınırlandırılmıştır. Kullanıcının talimatı gereği yeni CI veya benchmark çalışması başlatılmayacaktır; açık kapılar GY-09 toplu değerlendirmesine devredilmiştir.

**Katalog/erişilebilirlik istisnası:** Katalogda 48 tür bulunur. 34 etkin biyolojik olmayan tür için sözleşmede tanımlı etkin kaynak koşulları geçerlidir. 14 biyolojik tür katalogda tanımlı kalır ancak GY-07 authoritative harvest/yield sağlayıcısı ve doğrulanmış GY-08 entegrasyonu bulunmadığından etkin değildir. Bu 14 tür etkin kaynak sayısına ve dünya ölçeğindeki erişilebilirlik garantisine dahil değildir.

## GY-09 — Hibrit simülasyon altyapısı

Kapsam:
- simülasyon ayrıntı seviyeleri,
- etkin/uzak bölge yönetimi,
- özet simülasyon ve zaman atlatma,
- bölge yeniden etkinleştirme,
- olay önceliği ve catch-up kuralları.

Kabul:
- bölge ayrıntı seviyesi değiştirirken durum kaybı olmamalı,
- uzak zaman ilerlemesi tanımlı kurallarla hesaplanmalı,
- önemli olaylar uzak bölgelerde de korunmalıdır.

## GY-10 — Yerleşimler ve toplumlar

Kapsam:
- yerleşim koşulları,
- nüfus ve ihtiyaçlar,
- üretim ve tüketim,
- topluluk yapıları,
- yerleşimler arası ilişkiler.

Kabul:
- yerleşimler dünya koşullarına bağlı biçimde var olabilmeli,
- nüfus ve kaynak değişimleri izlenebilmelidir.

## GY-11 — NPC ve canlı faaliyetleri

Kapsam:
- bireysel varlık modeli,
- ihtiyaç ve faaliyetler,
- hareket ve görev davranışları,
- yerel etkileşimler,
- uzak bölgelerde toplulaştırılmış faaliyetler.

Kabul:
- bireysel ve toplulaştırılmış davranışlar arasında tutarlı geçiş sağlanmalıdır.

## GY-12 — Kalıcılık ve dünya devamlılığı

Kapsam:
- dünya kaydetme/yükleme,
- seed ve üretim sürümü,
- değişiklik kayıtları,
- kayıt sürümleme,
- bozuk kayıt yönetimi.

Kabul:
- kaydedilen dünya yeniden yüklendiğinde temel durumu korumalı,
- prosedürel temel ile sonradan değişiklikler doğru birleştirilmelidir.

## Görsel altyapı — Paralel teknik hat

Bu hat GY-01'den itibaren kontrollü biçimde ilerler:

1. SDL3 ile pencere ve giriş doğrulaması,
2. basit debug çizim altyapısı,
3. dünya koordinatlarını debug görünümünde gösterme,
4. yükseklik, biyom ve bölge verisini görselleştirme,
5. chunk yükleme ve simülasyon ayrıntı seviyelerini gösterme,
6. performans sayaçları ve debug panelleri.

Bu hat, dünya simülasyonu aşamalarını bloke etmemelidir. Nihai renderer ve grafik API'si teknik prototip ve donanım uyumluluğu değerlendirmesinden sonra seçilir.

## Aşama geçiş kuralı

Her aşama için ayrı bir çalışma kaydı hazırlanır:

- amaç ve kapsam,
- değiştirilecek modüller,
- bağımlılıklar,
- test planı,
- kabul ölçütleri,
- performans beklentisi,
- tamamlanma ve bilinen sınırlamalar.

Bir aşamanın sonraki aşamaya geçişi, kodun derlenmesinin ötesinde test ve kabul kanıtı gerektirir.
