# Aşama 8 — Kayıt/Yükleme Entegrasyonu Teknik Tasarımı

- Durum: Uygulama öncesi tasarım kararı
- Tarih: 2026-12-01
- Dal: `feature/world-time-core`
- Temel plan: [Aşama 8 geliştirme planı](stage-8-save-load-plan.md)
- İlgili kararlar: ADR-0005 ve ADR-0006

## 1. Gerçek API incelemesinden çıkan sınırlar

Bu tasarım, mevcut Aşama 1–7 API'lerini temel alır:

- `WorldInstance` kendi `WorldClock`, `WorldCalendarEpoch` ve `WorldCalendar` nesnelerinin sahibidir. `WorldDefinition` bugün yalnızca `WorldCalendarDefinition` taşır; ayrı bir world ID, world seed veya instance ID API'si yoktur.
- `WorldCalendarDefinition` kararlı `id` ve `version` taşır. Aşama 8'in dünya tanım referansı bu ikili ve epoch değeridir. API'de bulunmayan seed/algoritma kimliği üretilmez.
- `SimulationRuntime` pending whole ticks, fractional tick numerator, pause ve fail-stop durumunu taşır. Monotonic clock pointer'ı ve son örnek platforma/oturuma bağlıdır; bunlar kaydedilmez.
- `SimulationScheduler` pending/claimed/completed durumlarını, EventId ve stable sequence sayaçlarını, aktif tick/phase ve son commit bilgisini taşır. `ScheduledEventPipeline` tick checkpoint'i varken kayıt alınamaz.
- `ActionSystem` actor kayıtları, kanal kapasitesi, action instance'ları, komut kuyruğu, terminal outbox ve sayaçları taşır. Tick checkpoint/prepared state kaydedilemez. Definition içindeki `std::function` callback'ler kaydedilmez.
- `DeterministicRng` tek akışın state/increment bilgisini verebilir; depoda merkezi RNG stream owner/registry yoktur. Bu aşama RNG akışlarını kendiliğinden keşfetmeyecek; açıkça kaydedilen participant'lar kararlı stream ID ve RNG state sunacaktır.
- `TimeSkipController::execute` senkrondur; devam token'ı veya yield noktası sunmaz. Aynı thread'de çağrı sürerken dışarıdan güvenli save noktası yoktur. Save yalnızca çağrı öncesi/sonrası dış-tick sınırında alınabilir.

## 2. Container ve canonical binary format

Yeni üçüncü taraf serialization bağımlılığı eklenmez. Save container sürüm 1, açık little-endian alan kodlamasıyla canonical binary olacaktır.

Sabit header:
1. 8 byte magic: `ELDSAVE\0`.
2. uint32 format version (1).
3. producer application version (CMake project version, currently `0.1.0`). This is diagnostic metadata; compatibility is governed by schema and protocol versions.
4. uint64 payload byte length.
5. uint64 FNV-1a-64 checksum (yalnızca kazara bozulma tespiti; kriptografik güvenlik değildir).

Payload, sabit alan sırasıyla encode edilir. Integer genişlikleri sabittir; signed integer'lar iki'nin tümleyeni temsiliyle little-endian yazılır. String'ler uint32 byte uzunluğu + UTF-8 byte dizisidir. Byte payload'ları uint32 uzunluk + ham byte dizisidir. C++ object memory, struct padding, pointer, locale veya unordered iteration serialize edilmez.

Decode sınırları:
- Maksimum toplam save boyutu: 64 MiB.
- Maksimum tek string: 1 MiB.
- Maksimum tek opaque payload: 16 MiB.
- Maksimum event/action/provider/RNG kayıt adedi: kategori başına 100.000.
- Her count/length, allocation öncesinde kalan input ve üst sınırla karşılaştırılır.
- UTF-8 alanlar doğrulanır; kararlı kimlik alanları ASCII identifier sözleşmesini izler.
- Fazladan trailing byte, eksik alan, checksum mismatch, duplicate ID/order key ve geçersiz enum değeri reddedilir.

FNV-1a-64, yalnızca bütünlük/bozulma tespiti içindir; saldırgan save dosyasına karşı doğrulama veya anti-cheat sağlamaz.

## 3. SaveGame veri sözleşmesi

Üst seviye SaveGame şu alanları taşır:
- container format version, save schema version ve simulation protocol version;
- calendar definition ID/version;
- tüm `WorldCalendarEpoch` alanları ve authoritative WorldTick;
- Runtime continuation state;
- Scheduler continuation state;
- ActionSystem continuation state;
- kararlı kimlikli RNG stream kayıtları;
- kararlı ID + schema version + byte payload içeren extension participant kayıtları.

WorldDefinition doğrulaması, yükleme sırasında verilen immutable definition'ın calendar ID/version değerini save referansıyla karşılaştırır. Eksik world identity/seed API'si nedeniyle save bu aşamada world seed veya procedural generation parametresi iddiasında bulunmaz.

## 4. Runtime restore

Runtime snapshot:
- pending whole ticks;
- fractional tick numerator (0..999,999,999);
- paused;
- faulted ve fault message.

Monotonic clock pointer, son örnek ve baseline kaydedilmez. Restore sonrasında monotonic clock varsa ilk örnek yeni baseline olur; önceki süreç/uygulama kapalı kalma süresi simülasyona eklenmez.

Faulted snapshot reddedilmek yerine faulted olarak restore edilir; hata metni korunur. Runtime'ın faulted durumunu temizleyen genel bir persistence API'si bulunmaz. Böylece kayıt/yükleme fail-stop durumunu sessizce onaramaz. Pending tick ve fractional carry, WorldTick ve nanosecond aritmetik sınırlarıyla doğrulanır.

## 5. WorldInstance restore ve sahiplik

Yeni bir restore factory, doğrulanmış calendar definition + epoch + current tick'ten yeni WorldInstance üretir. Saatin doğrudan mutasyonu genel gameplay API'si olarak açılmaz; restore erişimi sınırlı factory/friend sınırında kalır.

Yükleme canlı WorldInstance'a alan alan yazmaz. Önce ayrı staging WorldInstance ve bütün sistem snapshot'ları oluşturulur. Restore tamamlanmış nesne kümesi tek bir sahiplik nesnesi olarak çağırana verilir; uygulama oturumu bu sahipliği tek swap/replace işlemiyle kabul edebilir. Staging başarısız olursa eski oturum nesnesine dokunulmaz.

## 6. Scheduler snapshot

Scheduler snapshot yalnızca `outside_tick` fazında ve claimed event bulunmadığında üretilebilir. Kaydedilenler:
- canonical sıralı Pending EventRecord listesi;
- EventId, scheduled tick, priority, stable sequence, event type;
- payload schema version + bytes;
- next EventId ve exhausted flag;
- next stable sequence ve exhausted flag;
- son committed tick + has-committed bilgisi.

Yalnızca pending event'ler kalıcıdır; completed kayıtlar runtime geçmişidir ve scheduler semantiği için gerekli değildir. Claimed event, aktif phase, aktif tick ve checkpoint restore edilmez. Restore, her event'in tick ilişkisini, ID/sequence benzersizliğini, sayaçların mevcut kayıtlardan ileri olmasını ve handler registry type/schema desteğini doğrular. Handler callback pointer'ı kaydedilmez.

## 7. ActionSystem snapshot ve definition registry

ActionSystem snapshot yalnızca `prepared_ == false` ve tick checkpoint yokken alınır. Snapshot şunları içerir:
- aktif ve retired ActorId kayıtları;
- actor/channel kapasite kayıtları;
- ActionInstance kimliği, actor, definition ID/version, payload schema/bytes, lifecycle, start/target/last-processed tick, progress ve terminal reason;
- pending cancel/interrupt komutları ve monoton command sequence;
- tüketilmemiş terminal outbox kayıtları;
- ActionId/command sequence sayaçları ve exhausted flag'leri.

ActionDefinition callback veya closure'ları kaydedilmez. Restore, (definition ID, definition version) anahtarını immutable registry'de çözer. Sabit süreli ve değişken süreli tanımlar aynı registry sözleşmesini kullanır; variable callback'in varlığı yalnızca tanım çözümlemesiyle sağlanır. Bulunamayan tanım, payload schema uyuşmazlığı, bilinmeyen lifecycle, actor referans hatası, duplicate ActionId veya terminal outbox idempotency çakışması load'u reddeder.

Terminal outbox ActionId ile tekilleştirilir ve tüketilmemiş haliyle saklanır. Save sırasında outbox drain yapılmaz; restore sonrası tüketiciye aynı kayıtlar yalnızca bir kez sunulur.

## 8. RNG ve extension participant sözleşmesi

RNG stream kayıtları kararlı ASCII stream ID, algoritma version ve `DeterministicRngState{state, increment}` taşır. ID'ler canonical lexical sırada yazılır; duplicate ID reddedilir. PCG32 v1 için increment tek olmalıdır. RNG stream'lerinin sahibi olan sistem, kendi stream'lerini participant snapshot'ına açıkça ekler; global/static RNG keşfi yapılmaz.

Gelecekteki sistemler için `SnapshotParticipant` sözleşmesi:
- kararlı ASCII participant ID;
- non-zero schema version;
- yalnızca kendi sahip olduğu devam durumunu veren immutable byte snapshot;
- restore için staging nesnesi üreten doğrulama/restore fonksiyonu;
- canonical sıralama ve duplicate ID reddi.

Bu aşamada sahte Entity/NPC/Population provider'ı oluşturulmaz. Bilinmeyen zorunlu participant reddedilir. `required=false` olan bilinmeyen kayıtlar staging participant olarak etkinleştirilmez; opaque payload olarak korunur ve sonraki snapshot'a aynen taşınır. Aynı ID için bir factory daha sonra kullanılabilir hale gelirse kayıt normal schema doğrulamasından geçirilerek restore edilir.

## 9. TimeSkip güvenli sınırı

TimeSkip senkron olduğundan işlem ortasında SaveGame API'si çağrılabilecek bir kontrol noktası yoktur. Bu sürüm yalnızca:
- time-skip çağrısından önce, pending real-time ticks sıfırken ve dış-tick sınırında;
- time-skip çağrısı döndükten sonra, Runtime faulted değilse ve pipeline/scheduler dış-tick sınırındaysa
snapshot'a izin verir.

Atlama sırasında commit hatası Runtime'ı faulted bırakır; böyle bir Runtime ancak faulted olarak kaydedilebilir ve faulted olarak restore edilir. Continuation token veya yarım segment serialization desteği iddia edilmez.

## 10. Atomic file publication

Dosya yazımı hedefle aynı dizinde benzersiz temporary file'a yapılır. Bütün byte'lar yazılır; write/flush başarısı doğrulanır; dosya içeriği OS seviyesinde flush edilir; ardından platformun replace/rename primitive'iyle hedef tek işlemde değiştirilir. POSIX'te aynı filesystem üzerindeki rename ve parent directory sync; Windows'ta write-through replace semantics kullanılır. Geçici dosya hedefle aynı dizinde olduğu için cross-volume rename yapılmaz.

Hata halinde temporary file temizlenir ve eski hedef dosyaya dokunulmaz. Platform replace işlemi başarısızsa eski dosya korunur. Directory durability garantisi platformun sunduğu seviyede belgelenir; standart `std::filesystem::rename` tek başına tüm platformlarda replace/durability garantisi olarak varsayılmaz.

## 11. Load transaction ve migration

Load önce dosya boyutunu sınırlar, header/length/checksum doğrular, ardından tüm SaveGame'i bellekte decode eder. Definition, handler, action ve participant registry'leri staging aşamasında çözülür. Yeni WorldInstance, Runtime, Scheduler, ActionSystem ve participant state'i canlı session dışında kurulur. Bütün cross-reference ve invariant kontrolleri geçmeden staging session yayımlanmaz.

İlk desteklenen schema sürümü 1'dir. Aynı sürüm doğrudan decode edilir. Henüz daha eski bir released format olmadığı için v1 öncesi migration yoktur; desteklenmeyen eski/gelecek sürümler açık uyumluluk hatası verir. Migration altyapısı sürüm adımları için ayrı registry biçiminde tasarlanır; v1'den sonraki migration gerçek eski fixture eklenmeden desteklenmiş sayılmaz. Decode/load kaynak dosyayı değiştirmez.

## 12. Structured persistence errors

Throwing APIs remain available for internal composition. Non-throwing entry points (`try_read_file`, `try_write_atomic`, `WorldSessionSlot::try_save`, `WorldSessionSlot::try_load`) return `PersistenceStatus` with stable `PersistenceErrorCode` values: `io_failure`, `invalid_save`, `unsupported_version`, `incompatible_content`, `unsafe_boundary`, and `restore_failure`. This keeps UI/application error handling independent of free-form exception text.

## 13. Test stratejisi ve bilinen uygulama kapıları

Catch2 v3 testleri gerçek fixture dosyalarıyla format header, checksum, truncation, length limits, future version, duplicate identity, scheduler pending event, ActionSystem lifecycle/command/outbox, RNG continuation, Runtime carry/fault/pause, staging rollback ve atomic replace hata enjeksiyonunu kapsar.

Aşama 1–7 mevcut testleri korunur. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release zorunludur. Yerel platformda doğrulanamayan bir özellik yalnızca CI başarılarıyla raporlanır; dört işin tamamı yeşil olmadan teknik kabul verilmez.

Bağımsız reviewer/Superpowers erişimi yoksa bu açıkça belirtilir. Context7 dokümantasyon doğrulaması, bağımsız kod incelemesi yerine geçmez.
