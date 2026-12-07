# GY-08 — Kaynaklar ve Doğal Döngüler: Bağlayıcı Teknik Sözleşme

- Aşama: GY-08
- Durum: Mimari sözleşme — kullanıcı tarafından onaylandı (2026-12-06)
- Mimari belge dalı: `docs/foundation`
- Ön koşullar: GY-04 Generation, GY-05 MacroGeography, GY-06 ClimateBiomes ve GY-07 Ecology kabul edilmiş olmalıdır.
- Dil/araç: C++20, mevcut CMake, Catch2/CTest ve mevcut CI matrisi.
- Kanonik girdiler: MacroGeography, ClimateBiomes, EcologyState/SpeciesCatalog, GenerationGraph/GenerationContext, WorldClock/WorldCalendar.
- Bu sözleşme GY-08 davranış ve sınırlarını tanımlar; uygulama dalındaki kabul raporu gerçekleşen kanıtı tutar.

## 1. Amaç

GY-08, dünya üzerinde bulunan doğal kaynakların başlangıç dağılımını ve zaman içindeki stok değişimini deterministik, ölçülebilir ve bölgesel olarak muhasebeleştirilebilir hale getirir. Kaynaklar coğrafya, biyom, mevsim ve GY-07 ekolojik durumuyla ilişkilendirilir; yenilenme, tüketim ve doğal kayıp oyun odaklı, basit ve sürümlü kurallarla işlenir. GY-08 bir hava durumu, iklim veya fiziksel hidroloji simülasyonu değildir.

Sistem ekonomik üretim zinciri veya oyuncu envanteri değildir. Dünya doğal sermayesinin simülasyon temelidir; sonraki ekonomi/yerleşim sistemleri bu veriyi tüketebilir.

## 1.1 GY-08 kapsam sınırı: doğal kaynaklar ve işlenmiş ürünler

GY-08 yalnızca doğal kaynakların evrensel kataloğunu, dünya/biome/coğrafya ile uyumlu prosedürel dağılımını, başlangıç ve authoritative stoklarını, doğal yenilenme/kayıp süreçlerini ve doğrulanmış doğal kaynak çıkarım muhasebesini kapsar. GY-08 doğal kaynakları işlenmiş ürünlere dönüştüren üretim/imalat sistemi değildir.

- `ResourceCatalog` yalnızca doğada bulunan veya ekolojik/coğrafi sistemlerden doğrudan elde edilen doğal kaynak türlerini tanımlar.
- Kereste/tahta, demir külçesi, çelik, kumaş, kâğıt, alet, silah, zırh, mobilya ve yapı bileşenleri gibi işlenmiş materyal ve ürünler `ResourceCatalog` kapsamı dışındadır.
- Cevher eritme, rafinasyon, kesme/işleme, üretim reçeteleri, üretim tesisleri, iş gücü, üretim girdisi-çıktısı ve ürün stokları GY-08'de uygulanmaz.
- GY-08 yalnızca sonraki üretim/ekonomi sistemlerinin tüketebileceği doğal kaynak miktarı ve çıkarım arayüzünü sağlar. Bu sistemlerin kaynakları ürünlere dönüştürmesi ileri aşamanın sorumluluğudur.
- İleride işlenmiş ürünler için ayrı bir `ProductCatalog`/`MaterialCatalog` ve üretim-reçete modeli tasarlanabilir; bunlar GY-08'in doğal kaynak kataloğuyla birleştirilmemelidir.

## 2. Bağlayıcı mimari kararlar

| Alan | Karar |
|---|---|
| Çözünürlük | GY-05 makro örnek kafesi; her kayıt kararlı örnek adresine bağlı |
| Kaynak modeli | Seed-independent evrensel katalog + seed-dependent dağılım + örnek başına stok/kapasite/durum |
| Sayısal temsil | Sabit genişlikli tamsayı/fixed-point; canonical artifact'te floating point yok |
| Üretim | GenerationGraph üzerinden sürümlü, deterministik başlangıç artifact'i |
| Simülasyon | WorldClock tabanlı günlük stok geçişi; basit çevresel uygunluk ve mevsim etkileri WorldCalendar/ClimateBiomes girdilerinden |
| Muhasebe | Her gün için başlangıç stok + yenilenme − tüketim − doğal kayıp = bitiş stok; kapasite taşması ayrı overflow olarak raporlanır |
| Determinizm | Sabit sıralama, RNG domain ayrımı, aynı sürüm/girdi ile aynı canonical hash |
| İşlem modeli | Günlük değişiklik staged/transactional; doğrulama geçmeden durum yayınlanmaz |
| Bütçe | GY-07'nin 4 GiB hedefi korunur; GY-08 ölçülen toplam pipeline tepe RSS bütçeyi aşamaz |
| Kapsam | Doğal stoklar ve doğal akışlar; ekonomi, fiyat, ticaret ve oyuncu envanteri hariç |

## 3. Modül ve bağımlılık sınırları

- `eldoria::resources` doğal kaynak türleri, stok kayıtları, konfigürasyon, doğrulama, canonical serialization/hash ve kaynak adresleme tiplerinin sahibidir.
- `eldoria::generation` başlangıç kaynak kataloğunu, dağılımı ve `NaturalResources` artifact'ini üretir.
- `eldoria::simulation` WorldClock günlük sınırlarında yenilenme, tüketim/harici çekim girdileri ve doğal kayıpları uygulayan geçişi yürütür.
- World/MacroGeography coğrafi kimlik, sınır ve örnek adresleme otoritesidir.
- ClimateBiomes ve Ecology yalnızca okunur girdidir; GY-08 bunların verisini kopyalayıp ikinci bir otorite oluşturamaz.

Yasaklar:
- Yeni WorldClock, takvim, RNG altyapısı, coğrafya/biom modeli veya genel scheduler oluşturmak.
- GY-09 LOD/uzak simülasyon yöneticisini uygulamak.
- GY-10 ve sonraki üretim/ekonomi aşamalarına ait yerleşim, ticaret, fiyat, işgücü, işlenmiş ürün kataloğu, üretim reçeteleri, imalat/rafine etme veya üretim zinciri geliştirmek.
- Renderer, SDL, App veya UI bağımlılığı eklemek.
- GY-07 EcologyState'i kaynak sistemi içinde yeniden temsil etmek ya da değiştirmek.
- Kaynak miktarlarını render frame başına güncellemek.

## 4. Kavramsal veri modeli

İsimler mevcut kod tabanındaki adlandırma/StrongId kurallarına uyarlanabilir; semantik değiştirilemez.

### 4.1 Kaynak kimliği ve katalog

- `ResourceTypeId`: Core StrongId ile uyumlu, türler arası karışmayan güçlü kimlik.
- `ResourceCatalog`: sürüm, generator kimliği/sürümü, konfigürasyon şeması, kararlı sıralı tür tanımları, canonical content hash ve generation metadata hash taşır.
- Evrensel kaynak kataloğu her dünya/seed için aynı tanımlı kaynak türlerini içerir. Seed katalog türlerini ekleyemez, silemez, kimliklerini veya tanımlarını değiştiremez; yalnızca `ResourceDistribution` ve stokların dünya bazlı üretimini etkiler. Katalog değişikliği açık katalog sürümü/content hash değişikliğidir.
- Katalog, kaynakları oyun tasarımı açısından en azından `core/essential`, `progression` ve `rare/strategic` erişilebilirlik sınıflarıyla işaretleyebilir. Bu sınıflandırma seed üretimi sırasında tür kataloğunu değiştirmez.
- Kimlikler unordered-container iterasyonuna veya yürütme sırasına bağlı üretilemez; çakışmalar açık hata olmalıdır.
- Tür sayısı, özellik aralıkları ve başlangıç dağılımı konfigürasyonla sınırlanır.

Her tür en az: kategori, yenilenebilirlik sınıfı, stok birimi (soyut ve tür başına sabit), uygun biyom/habitat kümesi, yükselti/deniz/karasal koşul kısıtları, başlangıç yoğunluğu aralığı, kapasite, yenilenme kuralı/sürümü, doğal kayıp kuralı/sürümü ve geçerli tüketim kanalı tanımlar.

Katalog türlerinin canonical v1.0 listesi ve kategori/erişilebilirlik/yenilenebilirlik/provider notları `docs/architecture/stage-8-universal-resource-catalog-v1.md` belgesinde tutulur. Bu katalog belgesi, sözleşmenin evrensel ve seed-independent katalog ilkesine bağlıdır; provider durumu uygulama/acceptance kanıtı yerine geçmez. Katalog sürümü veya tür semantiği değiştiğinde katalog sürümü ve canonical content hash açıkça güncellenir.

**GY-08 v1 biyolojik kaynak istisnası:** Evrensel katalogdaki 14 biyolojik tür tanımlı kalır ancak ilk uygulamada etkin değildir. GY-07'nin authoritative EcologyState/biyokütle verisi salt-okunur ekolojik durum girdisidir; kaynak çıkarımı için gerekli harvest/yield provider'ı, tür bazlı verim tanımı ve GY-08 generation/ledger entegrasyonunu tek başına sağlamaz. Bu nedenle ikinci bir biyokütle otoritesi veya doğrulanmamış stok üretimi yaratmamak için 14 türün tamamı, ilgili GY-07 provider/trait desteği ve GY-08 entegrasyon testleri tamamlanana kadar devre dışı tutulur. Bu türler evrensel katalog sayımına dahildir; etkin kaynak sayısına ve erişilebilirlik garantisine dahil değildir.

### 4.2 ResourceDistribution ve dünya adaleti

`ResourceDistribution`, evrensel katalogdan ayrı ve seed-dependent bir generation çıktısıdır; uygunluk, bölgesel yoğunluk, yatak/alan dağılımı ve başlangıç stoklarını içerir. Kaynak türü katalogda tanımlı değilse dağılım üretilemez.

### Erişilebilirlik garantisinin kapsamı

- Dünya ölçeğinde minimum erişilebilirlik garantisi yalnızca runtime'da **etkinleştirilmiş** ve bu sözleşmenin generation/provider/test koşullarını karşılayan `core/essential` ve ilerleme için zorunlu `progression` kaynak türlerine uygulanır. Evrensel katalogda tanımlı olmak tek başına bu garantiyi doğurmaz.
- Garanti her makro örnekte bulunmayı veya yüzeyde görünmeyi gerektirmez; dünya genelinde oyun ilerlemesini kilitlemeyecek biçimde erişilebilir rezerv bulunmasını gerektirir.
- `rare/strategic` türler için dünya çapında minimum bulunabilirlik garantisi yoktur; yokluk veya çok düşük miktar geçerli seed sonucu olabilir.
- Katalogda tanımlı fakat etkin olmayan türler için generation, stok veya erişilebilirlik garantisi verilmez. Bu türler etkinleştirme kapısı tamamlanana kadar yalnızca katalog tanımıdır.
- Sayısal minimum rezervler ve erişilebilirlik ölçütleri, etkin türler için dünya profili/ölçekleriyle birlikte açık konfigürasyon ve test fixture'larında tanımlanır; örtük veya seed'e göre değişen kurallar olamaz.

### 4.3 ResourceStock

Her makro örnek ve ResourceTypeId çifti için stok kaydı:
- örnek adresi,
- ResourceTypeId,
- mevcut miktar,
- azami kapasite,
- kalite/erişilebilirlik oranı (yalnızca tanımlıysa),
- durum/yenilenme parametreleri,
- kayıt şema sürümü.

Miktar ve kapasite negatif olamaz; miktar kapasiteyi aşamaz. Kaynak bulunmayan hücre için açıkça sıfır stok veya kayıt yokluğu politikalarından yalnızca biri artifact sürümünde seçilmeli ve tüm API'lerde tutarlı uygulanmalıdır. Sparse temsil tercih edilir; sıfır kayıtların tüm dünya örnekleri için gereksiz çoğaltılması yasaktır.

### 4.4 Bölgesel muhasebe

Bölgesel toplamlar, authoritative hücre stoklarından deterministik sırayla türetilen sorgu/rapor değerleridir; ikinci mutable stok otoritesi değildir. Bölgesel sınırlar GY-03/World adresleme kayıtlarından gelmelidir. Bir kaynağın stok kaydı tek bir makro örneğe aittir; bölgeler arası çift sayım yapılmaz.

## 5. Başlangıç üretimi (Generation)

Generation aşağıdaki mantıksal aşamaları graph üzerinden yürütür:
1. Girdi ve config sürüm/doğrulama; WorldBounds ve örnek sayısı kontrolü.
2. Seed-independent ResourceCatalog sürüm/hash doğrulaması (katalog seed ile üretilmez);
3. Coğrafya, iklim-biyom ve ekoloji girdilerinden kaynak uygunluk maskesi;
4. Seed'e bağlı ResourceDistribution ve kaynak alan/yoğunluk sinyalinin sürümlü bağımsız RNG domain'lerinde üretimi;
5. Kapasite ve başlangıç stoklarının uygun makro örneklere dağıtılması; core/progression erişilebilirlik invariantlarının doğrulanması;
6. Global invariant doğrulama ve artifact assembly.

Her aşama fail-fast Result/Diagnostic kullanır. Büyük ara alanlar typed GenerationContext outputs ile paylaşılır; artifact array'leri aşamalar arasında gereksiz kopyalanmaz. Aynı seed/config/generator sürümü ve aynı dependency artifact hash'leri canonical olarak aynı katalog, stok ve metadata hash'lerini üretmelidir. RNG domain adları ve sürümleri sözleşme/ADR'de sabitlenmeden implementation başlamamalıdır.

Kaynak dağılımı biyom sınıfından tek başına türetilmemelidir: MacroGeography deniz/kara, yükselti ve drenaj/havza alanları; ClimateBiomes bölgesel/mevsimsel sınıflandırma; EcologyState ise bitkisel biyokütle veya uygun canlı kaynakları gibi mevcut canlı durum girdileri olarak kullanılabilir. Bu girdiler oyun kurallarına uygun bölgesel farklılıklar üretmek içindir; günlük hava durumu veya fiziksel çevre denklemleri kurmak için değildir. GY-08 bu upstream artifact'leri değiştirmez.

## 6. Günlük doğal döngü ve stok muhasebesi

Simulation günlük dünya zamanı sınırında çalışır; WorldClock ilerletme yetkisi SimulationRuntime'da kalır. Günlük geçişte:
1. önceki authoritative stok snapshot'ı okunur,
2. o gün için yenilenme ve doğal kayıp hesapları sabit sıralı kurallarla belirlenir,
3. tüketim/çekim girdileri açık, doğrulanmış ve deterministik sırada uygulanır,
4. stoklar [0, capacity] aralığına sınırlandırılır; clamp/overflow/loss ayrı ledger alanlarında raporlanır,
5. bütün değişiklikler staged state üzerinde doğrulanır,
6. canonical state ve ledger atomik olarak yayımlanır.

Kaynak stok denkliği her kaynak türü ve örnek için:
`end = clamp(start + regeneration - extraction - natural_loss, 0, capacity)`.
Kapasiteye çarpan yenilenme fazlası kaybolur fakat `capacity_overflow` olarak ölçülür; negatif stok yaratacak tüketim sessizce uygulanmaz. Talep mevcut stoktan büyükse gerçekleşen tüketim stokla sınırlanır, karşılanmayan talep `unfulfilled_demand` olarak kaydedilir. Tüm alanlar overflow-safe aritmetik kullanır.

GY-08'in ilk sürümünde tüketici ekonomi sistemi bulunmadığından, tüketim API'si yalnızca doğrulanmış `ResourceDemand/Extraction` girdileri kabul eden saf geçiş sözleşmesidir. İlerideki ekonomi sistemi bu API'yi çağırabilir; kaynak modülü NPC/yerleşim davranışı üretmez.

### 6.1 Yenilenebilir ve yenilenemez kaynaklar

- Yenilenebilir kaynaklar türün sürümlü oyun kuralına göre günlük veya mevsimsel olarak yenilenebilir. Hesap, kaynak türü, bölgesel uygunluk, mevcut stok/kapasite ve gerekiyorsa mevsim bilgisini kullanır.
- Yenilenemez kaynaklar için doğal yenilenme sıfırdır; yalnızca açıkça tanımlanmış doğal kayıp veya tüketim stok azaltabilir.
- Kaynakların sınıfı ve kuralı katalogda açık olmalıdır; runtime'da örtük kategori tahmini yapılmaz.
- Mevsim geçişi WorldCalendar'dan türetilir; kaynak sistemi mevsim sayaçları oluşturmaz.
- ClimateBiomes girdileri bölgesel/mevsimsel uygunluk veya basit katsayı seçimi için kullanılabilir. Günlük yağış, sıcaklık, rüzgâr, buharlaşma, akış veya hava olayı üretilmez; fiziksel hidroloji/meteoroloji denklemleri uygulanmaz.
- Kural parametreleri sabit genişlikli/fixed-point ve sürümlü olmalı, stok sınırlarını korumalıdır. Parametreler gerçek dünya fiziksel katsayıları değil, açıkça adlandırılmış oyun dengesi değerleridir; sürümlü sabitler veya açık config olarak tanımlanır ve test fixture'larıyla doğrulanır.
- Doğal döngü v1 su kuralları: `WATER_FRESH` için günlük yenilenme oranı, `1000 ppm × (mevsimsel precipitation_milli / maximum_precipitation_milli) × (1 - aridity_ppm / 1,000,000)` biçiminde kapasiteye uygulanır; doğal kayıp oranı `500 ppm × aridity_ppm / 1,000,000` biçiminde mevcut stoğa uygulanır. `WATER_SALT` için günlük yenilenme kapasitenin `1000 ppm`'idir ve doğal kayıp uygulanmaz. Bunlar soyut oyun katsayılarıdır; fiziksel birim veya gerçek su döngüsü iddiası taşımaz.
- WATER_FRESH/WATER_SALT döngüsü ayrıntılı su çevrimi değil; bölgesel uygunluk, mevsimsel iklim girdileri ve sınırlı stok yenilenmesi/kaybı kurallarıdır. Tam hidrodinamik model kapsam dışıdır.
- Ekolojiye bağlı biyokütle türleri, GY-07'den gelen ilgili aggregate ile çelişen ikinci bir canlı biyokütle otoritesi oluşturmayacak şekilde read-only input/derived projection olarak tanımlanmalıdır.

## 7. Determinizm ve canonical format

- Sabit genişlikli alanlar ve açık endian/byte sırası.
- Hash'e struct belleği, padding, pointer, unordered container veya platforma bağlı serialization girmez.
- Kaynak türleri ResourceTypeId'ye; stoklar örnek adresi sonra ResourceTypeId'ye göre sıralanır.
- RNG alanları katalog üretimi, kaynak dağılımı ve gerekiyorsa doğal döngü alt süreçleri için ayrı domain/version kullanır; günlük geçişin RNG kullanıp kullanmadığı açıkça kaydedilir.
- Canonical content hash authoritative katalog + başlangıç stok alanını kapsar. Generation metadata hash seed, RNG derivation sürümü, generator/config sürümleri ve upstream artifact hash'lerini kapsar.
- Simulation snapshot hash'i katalog referansı, gün/tick continuation state, authoritative stoklar ve ledger continuation değerlerini sürümlü sırada kapsar.
- FNV gibi mevcut proje hash'i yalnızca integrity/regression fingerprint'tir; kriptografik güvenlik iddiası yoktur.

## 8. Performans, bellek ve ölçek

- 4 GiB hedef makine sınırı GY-07 ile uyumlu olarak korunur. Benchmark, GY-05 MacroGeography, GY-06 ClimateBiomes, GY-07 Ecology ve GY-08 Resource artifact'lerinin aynı süreçte tutulduğu pipeline peak RSS/working-set ölçümünü raporlar.
- En az Small 128×64, Medium 512×256, Large 2048×1024 profilleri çalıştırılır.
- Her profil generation, canonical encode/decode, günlük geçiş ve mevsimsel yeniden değerlendirme (uygulanıyorsa) sürelerini; artifact byte, sparse/dense kayıt sayısı ve tepe bellek ölçümünü raporlar.
- Bellek için rastgele bir düşük limit seçilmez; 4 GiB üst sınırı, GY-07 kabul edilen pipeline baseline'ı ve artışın açıklanmış bütçesi üzerinden karar verilir. GY-07 Large 2.82 GiB RSS baseline olduğundan, resource implementation admission/budget yaklaşımıyla kalan marjı kanıtlamalıdır.
- Fiziksel 4 GiB hedef makinede ölçüm yapılmadıysa bunu açıkça CI proxy olarak belirtir; doğrudan donanım doğrulaması iddia edilmez.

## 9. Test ve kabul kriterleri

### Birim ve invariant
- tür kimlik ayrımı, invalid/duplicate ID ve catalog version rejection,
- uygun olmayan deniz/biome/elevation/habitat koşullarında dağılımın reddi veya sıfır stok politikası,
- sıfır, maksimum kapasite, kapasite taşması, negatif/overflow arithmetic,
- renewable/non-renewable davranış ve basit bölgesel/mevsimsel kural sonuçları,
- fiziksel hava durumu/hidroloji simülasyonu gerektirmeden aynı girdilerde deterministik yenilenme,
- demand > stock, extraction ordering, unfulfilled demand,
- günlük ledger denklemi ve bölgesel toplamların authoritative stock ile eşleşmesi,
- sparse/dense canonical ordering ve hash fixture,
- malformed config/artifact/snapshot rejection.

### Determinism/integration
- aynı seed/config/upstream artifacts => aynı catalog/content/metadata hashes,
- RNG domain izolasyonu; bir domain tüketiminin diğer alanların çıktısını değiştirmemesi,
- sequential daily stepping ile SimulationRuntime schedule/time-skip yolunun aynı canonical resource state üretmesi,
- pause sırasında stokların değişmemesi; offline ilerleme olmaması,
- GY-05/06/07 artifact ve regresyon testleri bozulmaması,
- save/restore continuation testleri, yalnızca mevcut persistence entegrasyon yüzeyiyle.

### Platform ve kalite
- Ubuntu Debug/Release,
- Windows MSYS2 UCRT64 Debug/Release,
- CTest, clang-format ve mevcut clang-tidy kalite kontrolleri.
- Üç benchmark profili, rapor artifact'ları ve kabul raporu.
- Bütün CI matrisinin son commit'te yeşil olması.

GY-08 kapanışında rapor; commit SHA, CI run URL, test sayıları, benchmark CSV, peak RSS, artifact/hash fixture sonuçları, bilinen sınırlamalar ve tüm kriterler için kanıt bağlantıları içermelidir.

## 10. Kapsam dışı ve sonraki aşamalar

- Doğal kaynakları işlenmiş materyal veya ürüne dönüştürme (ör. demir cevherinden külçe/çelik; odun kütüğünden kereste/tahta; liften kumaş).
- ProductCatalog/MaterialCatalog, üretim reçeteleri, üretim tesisleri, iş gücü, üretim kapasitesi, ürün stokları ve imalat muhasebesi. Bunlar ayrı bir ileri üretim aşamasında tasarlanmalıdır.

- GY-09 hibrit simülasyon/LOD, uzak bölge catch-up veya region activation.
- GY-10 yerleşim ekonomisi, fiyat, ticaret, üretim zinciri ve nüfus talebi.
- GY-11 bireysel NPC/actor, pathfinding ve görev sistemi.
- Kaynak çıkarma animasyonu, UI, renderer, fiziksel gerçek dünya birimleri, günlük hava durumu simülasyonu, meteorolojik tahmin, fiziksel buharlaşma/yağış hesapları veya tam hidrodinamik.
- Yeni persistence formatı/versiyonlama sistemi; yalnızca mevcut snapshot/persistence sözleşmesine ek katılımcı.
- Paralel generation/simulation.

## 11. Aşama geçiş ilkesi

Bu sözleşme uygulama öncesi bağlayıcı referanstır. GY-08 kod dalında sözleşmeden sapma görülürse önce kanıtlanır ve mimari dalda karar kaydıyla çözülür; uygulama dalında örtük tasarım değişikliği yapılmaz. **Resmî teknik kabul**, ilgili test/CI/performance ve muhasebe invariant kanıtları tamamlanmadan verilemez. Kullanıcının 2026-12-07 tarihli kararıyla mevcut çalışma kapsamının şimdilik idari olarak kapatılması bu teknik kabul şartlarını ortadan kaldırmaz; açık kalite/performance kapıları GY-09 toplu değerlendirmesine devredilmiştir. Katalogda tanımlı ancak etkin olmayan türler, etkinleştirme kapısı tamamlanmadan erişilebilirlik garantisi kapsamına alınamaz.
