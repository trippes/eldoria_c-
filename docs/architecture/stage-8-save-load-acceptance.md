# Aşama 8 — Kayıt/Yükleme Kabul ve Doğrulama Kaydı

- Durum: **Uygulama adayı — resmî kapanış yapılmadı**
- Dal: `feature/world-time-core`
- Kapsam: Aşama 8 — Save/Load Integration
- Teknik tasarım: [stage-8-save-load-design.md](stage-8-save-load-design.md)
- Korunan başlangıç planı: [stage-8-save-load-plan.md](stage-8-save-load-plan.md)

## 1. Uygulanan bileşenler

- Canonical little-endian SaveGame container: magic, format/schema/protocol sürümleri, producer application version, payload uzunluğu ve FNV-1a-64 bozulma kontrolü.
- Decode tarafında boyut sınırları, UTF-8, boolean/enum, checksum, truncation, trailing data, future format/schema ve canonical re-encode doğrulaması.
- Gerçek v1 binary golden fixture: `tests/fixtures/save-v1-golden.eldsave`.
- Aynı dizinde geçici dosyaya yazma, dosya flush ve platform replace: POSIX `fsync + rename`, Windows `FlushFileBuffers + MoveFileExW(REPLACE_EXISTING | WRITE_THROUGH)`.
- Runtime continuation snapshot/restore: pending ticks, fractional carry, pause, fault state; process-local monotonic sample kaydedilmez ve restore sırasında yeni baseline alınır. Faulted runtime healthy duruma geri yazılamaz.
- Scheduler pending-event snapshot/restore: EventId, ordering key, payload/schema, sayaçlar ve committed tick; aktif tick/claimed event sınırında snapshot reddi.
- Event handler registry event type + payload schema eşleşmesini doğrular. Eksik veya uyumsuz zorunlu handler ile load reddedilir.
- ActionSystem snapshot/restore: actor/channel state, lifecycle, progress, pending command queue, terminal outbox ve sayaçlar. ActionDefinition callback'leri serialize edilmez; ID/version registry üzerinden çözülür.
- Terminal outbox ActionId ile tekilleştirilir ve restore sonrası bir kez drain edilir.
- Adlandırılmış PCG32 RNG stream registry: stable stream ID, algorithm version, state ve increment.
- Gelecek sistemler için SnapshotParticipant factory sözleşmesi. Zorunlu ve çözümlenemeyen participant load'u reddeder; bilinmeyen optional kayıtlar korunur. Entity/NPC için sahte provider eklenmemiştir.
- Structured non-throwing persistence status API: I/O, invalid save, unsupported version, incompatible content, unsafe boundary ve restore failure kodları.
- WorldInstance restore factory ve WorldSession staging. WorldSessionSlot, decode + bütün restore adımları başarılı olmadan aktif session pointer'ını değiştirmez.
- Mevcut CMake/CI yapısına yeni persistence kaynakları ve testler eklendi; SDL3 veya yeni üçüncü taraf serialization bağımlılığı eklenmedi.

## 2. Test kapsamı

Testler aşağıdaki davranışları kapsar:

- SaveGame round-trip ve byte-for-byte canonical re-encode.
- Golden fixture okuma.
- Magic/checksum/truncation/future format reddi.
- Duplicate event/action identity, invalid fractional carry, invalid UTF-8 ve payload/count sınırları.
- Atomic replacement ve encode hatasında eski dosyanın korunması.
- Runtime carry/pause/fault restore ve monotonic baseline yenileme.
- Scheduler pending event, counter continuation ve aktif tick snapshot reddi.
- WorldInstance restore tick doğrulaması.
- Action definition registry, pending command, terminal outbox ve idempotent drain.
- Event handler type/schema uyumluluğu.
- Snapshot participant required/optional davranışı.
- RNG continuation ve bilinmeyen algoritmanın reddi.
- WorldSession staging, missing save, bozuk/uyumsuz load sırasında aktif session'ın korunması.

## 2.1. Son inceleme sertleştirmeleri

- SaveGame encoder artık tekil string/payload limitlerinin yanında toplam serialized buffer boyutunu yazım sırasında sınırlar; çok sayıda geçerli küçük kayıtla toplam boyut limitinin aşılması halinde bellek büyümesi 64 MiB üstüne taşınmadan hata verir.
- `WorldSession::restore` doğrudan `SaveGame` nesnesiyle çağrıldığında da aynı genel SaveGame doğrulamasını uygular. Dosya decode yolunu atlayan çağrılar desteklenmeyen schema/protocol veya geçersiz metadata ile oturum kuramaz.
- Doğrudan restore doğrulaması için negatif test eklendi.
- `read_file` artık dosya boyutunu yol üzerinden ayrı bir `file_size` çağrısıyla değil, açılmış dosya akışı üzerinden belirler; atomik dosya değiştirme sırasında boyut kontrolü ile okuma hedefinin ayrışması önlenir. Bu sertleştirme son HEAD CI tarafından henüz doğrulanmamıştır.

## 3. Bilinçli kapsam sınırları

1. **World identity:** Mevcut WorldDefinition yalnızca calendar definition kimliği/sürümünü sunuyor. API'de bulunmayan world ID, procedural seed veya generator parametresi uydurulmadı.
2. **TimeSkip:** TimeSkipController senkron ve continuation token sunmuyor. Save yalnızca dış-tick/commit sınırlarında mümkün; yarım atlama continuation'ı desteklenmiş gibi gösterilmiyor.
3. **Migration:** v1 ilk desteklenen SaveGame schema'sıdır. Önceki yayımlanmış bir SaveGame formatı bulunmadığından hayalî bir v0 migration yazılmadı. Bilinmeyen/gelecek format ve schema sürümleri açıkça reddedilir. İlk eski format yayımlandığında gerçek v0 fixture ve migration adımı eklenmelidir.
4. **Providers:** Genel participant factory sözleşmesi hazırdır; bu aşamada sahte entity/NPC/population provider'ı eklenmemiştir.
5. **Atomic durability:** POSIX dosya fsync + rename ve parent-directory sync; Windows FlushFileBuffers + write-through replace kullanılır. Dosya sistemi/cihazın sunduğu fiziksel dayanıklılık garantileri platforma bağlıdır.

## 4. CI ve denetim

- Mevcut workflow matrisi korunmuştur: Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release.
- Başlangıç tabanı commit'i `c72d7cf2580fe77a99c47a22b5d1520dc84e09da` için dört CI işi başarılıydı.
- `278ff9f8a19c220ec83ca0529c387f5d5e8e1833` HEAD'inde run `46752933709` dört işin tamamını yaklaşık 2 saniyede `failure` ile bitirdi. GitHub Jobs API'sinde her iş `runner_id: 0`, boş `runner_name`, `steps: []` olarak görünüyor; log indirme endpoint'i `404 BlobNotFound` döndürüyor. Failed jobs rerun (attempt 2) aynı dört işi aynı şekilde runner atanmadan sonlandırdı.
- Bu bulgu, derleme/test komutlarının çalışmadığını gösterir; bu CI sonucu kaynak kodu derleme hatası olarak yorumlanamaz. Muhtemel engel GitHub-hosted runner dispatch aşamasında, örneğin private-repository Actions kotası/harcama limiti veya hesap/depo Actions politikasıdır. Bağlı GitHub API erişimi hesap faturalandırma ve tüm Actions policy ayarlarını göstermediği için kök neden doğrulanmış değildir.
- GitHub Status geçmişinde Aralık 2026 için raporlanmış bir Actions olayı görünmüyor. Runner atanmadan biten işler için kod değişikliği yapmak yerine önce hesap/depo Actions erişimi ve Billing & plans / Actions usage / spending limit kontrol edilmelidir.
- Commit `8ea987b8b9d22817fce09151d0dad03c9824d291` için dört CI işi başarılıdır; Ubuntu Debug test çıktısı 186/186 testin geçtiğini doğrular.
- Producer-version ve structured-status eklemelerini içeren sonraki HEAD için GitHub Actions işleri anında `failure` ile sonuçlandı; job step/log kaydı üretilemedi. Bu nedenle bu eklemeler CI tarafından henüz doğrulanmış değildir. En güncel HEAD için 4/4 yeşil sonuç kapanış ön koşuludur.
- Context7 üzerinden C++20, CMake ve Catch2 dokümantasyon başlıkları kontrol edilmiştir.
- `PersistenceStatus`/`PersistenceErrorCode` testleri non-throwing API sonuçlarını doğrular; bu yeni testler henüz son HEAD CI'sında doğrulanmamıştır.
- Superpowers bağımsız denetim aracı bu oturumda mevcut değildir. Bu nedenle Superpowers denetimi yapılmış gibi raporlanmamıştır. Bağımsız denetim yapılması kapanış ön koşuludur.

## 5. Kapanış ön koşulları

- En güncel `feature/world-time-core` HEAD'i için dört CI işinin tamamı başarılı olmalı.
- Son diff, Aşama 1–7 koruma sınırları ve serialization/load invariants açısından tekrar incelenmeli.
- Bağımsız denetim sonucu eklenmeli veya kullanıcı tarafından kabul edilen alternatif denetim yöntemi belgelenmeli.
- Yerel checkout, remote dalın son commit'ine fast-forward edilerek test edilmelidir.
- Kullanıcının açık onayı olmadan Aşama 8 kapatılmayacak ve Aşama 9 başlatılmayacaktır.

**Bu belge kapanış raporu değildir.** Aşama 8, son CI ve bağımsız denetim tamamlanana kadar açık kalır.
