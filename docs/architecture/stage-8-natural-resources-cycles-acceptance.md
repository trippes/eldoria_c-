# GY-08 — Kaynaklar ve Doğal Döngüler: Uygulama ve Kabul Kanıt Kaydı

Bu belge GY-08'in **uygulama ve kabul kanıt kaydıdır**. Gerçekleşen kapsamı, commit/test/CI kanıtlarını ve açık kalite/performance kapılarını korur. Aşamanın kullanıcı kararıyla şimdilik kapatılması ve GY-09'a devri ayrı [GY-08 Kapanış Raporu](stage-8-natural-resources-cycles-closure-report.md) içinde tutulur. Bu belgenin mimari dalda bulunması uygulama dalındaki kodun taşındığı veya değiştirildiği anlamına gelmez.

- Branch: `feature/kaynaklar-ve-dogal-donguler`
- Bağlayıcı referans: `docs/foundation` GY-08 contract + universal catalog v1.0
- Son incelenen uygulama commit'i: `f8b7692136070aeb85b678d5f847448b4e54e03b`
- Durum: **GY-08 çalışması kullanıcı kararıyla 2026-12-07 tarihinde şimdilik kapatıldı; resmî teknik kabul verilmedi. Açık kapılar GY-09 toplu değerlendirmesine devredildi.**
- Rapor niteliği: Uygulama kanıtları ve açık kabul kapıları kaydıdır; idari kapanışın kapsamı ayrı kapanış raporunda açıklanır.

## Uygulanan kapsam

- 48 sabit ResourceTypeId; canonical ID sıralaması ve versioned FNV-1a katalog fingerprint.
- 34 non-biological provider etkin; 14 biyolojik tür katalogda tanımlı kalmakla birlikte GY-07 authoritative harvest/yield provider ve doğrulanmış çıkarım/yield entegrasyonu bulunmadığı için bilinçli olarak etkinleştirilmemiştir. GY-07 biyokütlesinin salt-okunur aggregate projection'ı, hasat/yield sağlayıcısı veya çıkarım yetkisi yerine geçmez.
- MacroGeography/ClimateBiomes world, seed, grid ve artifact hash uyumu.
- Domain-separated RNG, sparse stock field, capacity invariants, content/metadata fingerprints.
- Aktif core/progression türleri için world-artifact seviyesinde erişilebilir stok garantisi.
- Transactional günlük ledger: yenilenme, kapasite taşması, gerçekleşen/karşılanmayan çıkarım ve doğal kayıp.
- Canonical little-endian serialization/deserialization ve 16 MiB parçalı SaveGame SnapshotParticipant manifest/payload köprüsü.
- GenerationGraph / GenerationContext üzerinden typed NaturalResourceWorld artifact üretimi.
- SimulationPipeline `world_state_transitions` fazında günlük sınır sağlayıcısı; birden fazla atlanan günün sıralı ve deterministik işlenmesi.
- EcologyState bitkisel biyokütlesi için salt-okunur, örnek hücre bazlı aggregate projection; ikinci stok otoritesi veya bağımsız biyokütle persistence'ı yok.
- Yerleşik günlük su döngüsü sağlayıcısı: MacroGeography ve ClimateBiomes girdilerinden mevsime bağlı, deterministik oyun katsayılarıyla freshwater yenilenmesi/kaybı ve saltwater yenilenmesi üretir. Fiziksel hava durumu veya hidrodinamik simülasyon değildir.
- Sağlayıcı API'si hem harici `ResourceDailyDeltaProvider` hem de yerleşik geography/climate overload'u ile SimulationPipeline'a bağlanabilir. Referansla yakalanan world/geography/climate nesnelerinin pipeline ömrü boyunca yaşaması API sözleşmesidir.

## Günlük su kuralları

Katsayılar soyut oyun dengesi değerleridir; fiziksel ölçüm veya gerçek dünya su döngüsü iddiası taşımaz.

- `WATER_FRESH`: günlük yenilenme oranı = `1000 ppm × (seasonal precipitation_milli / maximum_precipitation_milli) × (1 - aridity_ppm / 1,000,000)`; kapasiteye uygulanır.
- `WATER_FRESH`: günlük doğal kayıp oranı = `500 ppm × aridity_ppm / 1,000,000`; mevcut stoğa uygulanır.
- `WATER_SALT`: günlük yenilenme kapasitenin `1000 ppm`'idir; doğal kayıp yoktur.
- Mevsim sırası `WorldSeason` ve `ClimateSeason` enum'larında spring/summer/autumn/winter olarak aynıdır.
- Diğer kaynak türlerine GY-08 v1 için yeni günlük yenilenme/kayıp katsayısı uydurulmaz.

## Test kapsamı envanteri ve çalıştırma kanıtının sınırı

Aşağıdaki senaryolar `tests/resources/natural_resources_tests.cpp` içinde tanımlıdır. Bu liste test kapsamının kodda bulunduğunu gösterir; her senaryonun son commit üzerinde ayrıca çalıştırıldığı iddiası değildir:

- Katalog kimlikleri, canonical hash/fingerprint ve provider durumları.
- Kaynak generation determinism, geography/climate uyumu, dağılım ve erişilebilir rezerv invariants.
- Günlük ledger denkliği, kapasite taşması, extraction/unfulfilled demand, doğal kayıp, non-renewable koruması ve başarısız geçişte state mutation olmaması.
- Günlük callback'in world-state phase ve gün sınırında çalışması.
- Canonical bytes ve chunked snapshot participant round-trip; eksik/truncated snapshot rejection.
- Günlük zaman atlama catch-up ve sequential/pipeline state parity.
- GY-07 EcologyState bitkisel biyokütle aggregate projection ve malformed state rejection.
- `WorldSession → SaveGame encode/decode → SnapshotParticipantRegistry restore → WorldSession snapshot` continuation testi. Test canonical/metadata/snapshot hash'lerini, ledger chain hash'ini, işlenen günü ve stokları karşılaştırır.
- Yerleşik su sağlayıcısının deterministik mevsim girdileri, formülleri, yanlış climate hash reddi ve günlük SimulationPipeline bağlantısı.
- Yerleşik su sağlayıcısıyla 120 günlük sequential stepping ve tek pipeline time-skip catch-up arasında stok, katalog/content hash, metadata hash, ledger-chain hash ve snapshot hash parity testi.

Önemli kayıt/yükleme commitleri: `567331ba669fad27a6249f7b436afa17432d41bd`, `52d4e5914b0cbf83a051ca20e666a403e2280dd4`.

Yerleşik sağlayıcı uygulama/test commitleri:
- Header API: `86e5d703bb3e9bc3a1b971f0328747a1a784d7f3`
- İlk hesaplama ve pipeline overload'u: `42d74becf4a690dd802f552f177e62c2d50191bd`
- Adlandırılmış katsayılar: `f5dccfd82f208d173ca5ceba363c7d3be5399103`
- İlk sağlayıcı testi: `6e31f9730f9dbc9e55c13b78e9fba82f6ff041d2`
- Yerleşik sağlayıcı sequential/time-skip parity testi: `6c3dcb1a25608e6240bae86ed5b23a9fe82cb019`
- Lambda lifetime capture düzeltmesi: `63cf70d7209cb7cf9090b7ebfee020f4cc3bcc75`

## CI doğrulama kaydı

- Run #590 (`47893379914`), uygulama commit'i `f8b7692136070aeb85b678d5f847448b4e54e03b` üzerinde tamamlandı.
- Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug ve Windows MSYS2 UCRT64 Release işlerinin tamamı başarılı oldu; her platformda CMake configure/build ve CTest adımları geçti.
- C++ formatting/static-analysis işi `clang-format --dry-run --Werror` aşamasında başarısız oldu. Raporlanan dosyalar: `include/eldoria/resources/natural_resources.hpp`, `src/resources/natural_resources.cpp`, `src/resources/natural_resources_persistence.cpp`, `tests/resources/natural_resources_tests.cpp`, `tests/ecology/ecology_benchmark.cpp`.
- Bu nedenle clang-tidy adımı çalışmadı. GY-08'e ait kodun platform derleme/test doğrulaması başarılıdır; biçimlendirme ve statik analiz doğrulaması başarılı değildir.
- Benchmark işleri atlandı. Benchmark veya 4 GiB peak RSS sonucu bu kayıtta başarılı kabul edilmez.
- Run: https://github.com/trippes/eldoria_c-/actions/runs/47893379914

## Runtime ve persistence sınırı

- Kaynak modülü, mevcut SimulationPipeline'a açıkça kaydedilebilen bir günlük sistem sağlar; yeni WorldClock, scheduler veya ikinci runtime oluşturmaz.
- `WorldSession` genel amaçlı oturum/persistence katmanıdır. Uygulama deposunda oyuncunun yeni oyun başlatma akışını yöneten tamamlanmış bir composition root bulunmadığından GY-08 bu aşamada yeni bir oyun başlatma sistemi icat etmez.
- Kaynak SnapshotParticipant'ları mevcut SaveGame/WorldSession katılımcı arayüzüne eklenir. Mevcut WorldSession continuation testi bu entegrasyon yüzeyini doğrular; oyun katmanının artifact sahipliği ve kayıt sağlayıcılarını kurması daha üst seviye composition sorumluluğudur.
- Bu nedenle “WorldSession kaynak sistemini kendiliğinden üretir ve bağlar” GY-08 kabul koşulu değildir. GY-08'in sorumluluğu kararlı kaynak API'si, günlük sistem kaydı ve mevcut snapshot participant köprüsüdür.

## Performans ve benchmark

`tests/ecology/ecology_benchmark.cpp` mevcut benchmark yürütücüsü içinde GY-08 ölçümlerini de içerir:

- Small 128×64, Medium 512×256, Large 2048×1024 profillerinde kaynak generation.
- Canonical serialization round-trip.
- Resource SnapshotParticipant encode/restore.
- Günlük resource transition.
- Small profilde 360 günlük sequential/pipeline catch-up kaynak state parity.
- Pipeline benchmark sürecinde 4 GiB peak RSS üst sınırı kontrolü.

Benchmark kodunun bulunması ölçümün çalıştırıldığı veya bütçenin sağlandığı anlamına gelmez. Bu oturumda benchmark başlatılmadı.

## Açık doğrulama / kabul engelleri

- Run #590, `f8b7692136070aeb85b678d5f847448b4e54e03b` uygulama commit'inde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release build + CTest adımlarının başarılı olduğunu gösterir. Bu kanıt yalnızca söz konusu commit ve run kapsamı için geçerlidir; daha sonraki kod commit'leri için ayrıca sonuç varsayılmaz.
- `clang-format --dry-run --Werror` başarısızdır; raporlanan beş dosya için biçimlendirme kapısı açık/başarısız durumdadır.
- clang-tidy adımı, önceki formatting adımı başarısız olduğu için çalışmamıştır; statik analiz kapısı açık durumdadır.
- Small/Medium/Large benchmark sonuçları, benchmark CSV/raporları ve 4 GiB peak RSS ölçümü mevcut değildir; performans/bellek kapısı açık durumdadır.
- Golden hash fixture sonuçlarının son uygulama commit'inde CI tarafından doğrulandığına ilişkin bağımsız kanıt bu kayıtta bulunmamaktadır.
- Kullanıcının açık talimatı gereği yeni CI/workflow veya benchmark çalışması başlatılmamıştır.

## Kabul kararı

GY-08'in mevcut uygulama çalışması kullanıcı kararıyla 2026-12-07 tarihinde şimdilik kapatılmıştır. Bu karar **resmî teknik kabul değildir**. Run #590'da dört hedef platformun build ve CTest adımları başarılıdır. Buna karşılık clang-format kapısı başarısız, clang-tidy çalıştırılmamış, benchmark çıktıları ve 4 GiB peak RSS kanıtı elde edilmemiştir. Bu nedenle teknik kabul verilmemiş; açık kalite/performance kapıları GY-09 sırasında yapılacak toplu denetim ve planlamaya devredilmiştir. Bu kayıttaki kanıtlar yalnızca belirtilen commit ve CI run kapsamı için geçerlidir. Kullanıcının talimatı gereği yeni CI veya benchmark çalışması başlatılmayacaktır. İdari kapanışın sınırları [GY-08 Kapanış Raporu](stage-8-natural-resources-cycles-closure-report.md) içinde kayıtlıdır.

## Açık istisna ve kapsam dışı

- 14 biyolojik kaynak türü katalogda tanımlıdır ancak GY-07 authoritative harvest/yield sağlayıcısı ve doğrulanmış çıkarım entegrasyonu bulunmadığından etkin değildir. GY-07 bitkisel biyokütlesinin read-only projection'ı bu gereksinimi karşılamaz. Bu 14 tür, etkin kaynak sayısına ve etkin kaynaklara uygulanan erişilebilirlik garantisine dahil değildir; etkinleştirme için ilgili provider, generation/ledger entegrasyonu, test ve benchmark kapıları tamamlanmalıdır.
- İşlenmiş ürün, rafinasyon, imalat, ekonomi, ticaret veya oyuncu envanteri.
- Fiziksel meteoroloji/hidrodinamik, günlük yağış veya buharlaşma simülasyonu.
- GY-09 LOD/uzak simülasyon ve sonraki aşama sistemleri.
