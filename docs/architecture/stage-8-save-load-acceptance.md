# Aşama 8 — Kayıt/Yükleme Kabul ve Doğrulama Kaydı

- Durum: **KAPATILDI — 2026-12-02 (kullanıcı onayı)**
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
- `read_file` artık dosya boyutunu yol üzerinden ayrı bir `file_size` çağrısıyla değil, açılmış dosya akışı üzerinden belirler; atomik dosya değiştirme sırasında boyut kontrolü ile okuma hedefinin ayrışması önlenir.
- Non-throwing okuma API'lerinde dosya açılamaması, boyut/seek/okuma hataları `std::system_error` ve `std::errc::io_error` ile sınıflandırılır; böylece I/O hataları `restore_failure` yerine `io_failure` olarak raporlanır. Bu düzeltme commit'i: `20b46dcc662b6481fd92cf56fc0ac1fe235e1651`.

## 3. Bilinçli kapsam sınırları

1. **World identity:** Mevcut WorldDefinition yalnızca calendar definition kimliği/sürümünü sunuyor. API'de bulunmayan world ID, procedural seed veya generator parametresi uydurulmadı.
2. **TimeSkip:** TimeSkipController senkron ve continuation token sunmuyor. Save yalnızca dış-tick/commit sınırlarında mümkün; yarım atlama continuation'ı desteklenmiş gibi gösterilmiyor.
3. **Migration:** v1 ilk desteklenen SaveGame schema'sıdır. Önceki yayımlanmış bir SaveGame formatı bulunmadığından hayalî bir v0 migration yazılmadı. Bilinmeyen/gelecek format ve schema sürümleri açıkça reddedilir. İlk eski format yayımlandığında gerçek v0 fixture ve migration adımı eklenmelidir.
4. **Providers:** Genel participant factory sözleşmesi hazırdır; bu aşamada sahte entity/NPC/population provider'ı eklenmemiştir.
5. **Atomic durability:** POSIX dosya fsync + rename ve parent-directory sync; Windows FlushFileBuffers + write-through replace kullanılır. Dosya sistemi/cihazın sunduğu fiziksel dayanıklılık garantileri platforma bağlıdır.

## 4. CI ve denetim

- Güncel workflow matrisi: Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release.
- Önceki başarılı doğrulama commit'i `8ea987b8b9d22817fce09151d0dad03c9824d291` üzerinde dört CI işi başarılıydı; Ubuntu Debug çıktısı 186/186 testi doğrulamıştı.
- Sonraki geliştirme commit'lerinde GitHub-hosted runner tahsis sorunu yaşandı. Depo Public yapıldıktan sonra workflow yeniden çalıştırıldı; runner tahsisi gerçekleşti ve derleme/test adımlarına ulaşıldı.
- İlk gerçek test çalışmasında iki non-throwing persistence testi, I/O hatalarının yanlışlıkla `restore_failure` olarak sınıflandırılması nedeniyle başarısız oldu. Kaynak düzeltmesi `20b46dcc662b6481fd92cf56fc0ac1fe235e1651` commit'iyle yapıldı.
- **Nihai CI doğrulaması:** GitHub Actions run `46761173101`, run number 185, HEAD `20b46dcc662b6481fd92cf56fc0ac1fe235e1651`; 2026-12-01 tarihinde `success` sonucu ile tamamlandı. Dört işin tamamı başarılıdır:
  - `debug / Ubuntu` — configure, build ve automated tests başarılı.
  - `release / Ubuntu` — configure, build ve automated tests başarılı.
  - `debug / Windows (MSYS2 UCRT64)` — configure, build ve automated tests başarılı.
  - `release / Windows (MSYS2 UCRT64)` — configure, build ve automated tests başarılı.
- CI kaydı: https://github.com/trippes/eldoria_c-/actions/runs/46761173101
- Context7 üzerinden C++/CMake teknik belgeleri sorgulanmıştır. Context7 dokümantasyon desteğidir; bağımsız kod denetimi yerine geçtiği iddia edilmemektedir.
- Superpowers bağımsız denetim aracı bu oturumda mevcut değildir; bu nedenle Superpowers denetimi yapılmış gibi raporlanmamıştır.

## 5. Kapanış kararı ve kayıtlı sınırlamalar

- Kullanıcı 2026-12-02 tarihinde Aşama 8'in kapatılmasını açıkça onaylamıştır.
- Son HEAD için dört platform/configuration CI işi başarılıdır; derleme ve otomatik test adımları tamamlanmıştır.
- Kullanıcı yerel bilgisayarında değişiklik yapmadığını ve geliştirme sürecinin GitHub üzerinden yürütüldüğünü belirtmiştir. Bu nedenle yerel checkout üzerinde ayrıca fast-forward/test yapıldığı iddia edilmemektedir.
- Bağımsız Superpowers denetimi yapılmamıştır; bu durum kayıt altına alınmıştır ve tamamlanmış bir denetim gibi sunulmamaktadır.
- Önceki bölümde belirtilen kapsam sınırları (world identity verisinin mevcut API'de bulunmaması, TimeSkip continuation desteğinin olmaması, v1 öncesi migration bulunmaması ve gerçek entity/NPC provider'larının kapsam dışında tutulması) geçerliliğini korur.
- Aşama 8 kapsamı ve mevcut kabul seviyesi kullanıcı tarafından kabul edilerek kapatılmıştır. Bu karar, kayıtlı kapsam sınırlarını veya yapılmamış denetimleri geriye dönük olarak tamamlanmış saymaz.

**Kapanış sonucu:** Aşama 8 — Kayıt ve Yükleme Entegrasyonu — kullanıcı onayıyla kapatılmıştır. Aşama 9 ayrı planlama ve kullanıcı onayı olmadan başlatılmaz.
