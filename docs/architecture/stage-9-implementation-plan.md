# GY-09 — Hibrit Simülasyon Altyapısı: Uygulama Planı

- Aşama: GY-09
- Belge türü: Uygulama yürütme planı (mimari referans; kabul/closure kanıtı değildir)
- Hedef branch: `docs/foundation`
- Kanonik sözleşme: [GY-09 Bağlayıcı Teknik Sözleşmesi v1.2](../architecture/stage-9-hybrid-simulation-contract.md)
- Tasarım eki: [GY-09 Uygulama Öncesi Tasarım Netleştirmesi](../architecture/stage-9-preimplementation-design.md)
- Uygulama branch'i: `feature/hibrit-simulasyon`
- Durum: Plan; GY-09 teknik kabulü açık

## Amaç ve sınırlar

Bu plan, GY-09'un mevcut bağlayıcı sözleşmesi ve A–E tasarım kapılarıyla uyumlu biçimde uygulama işlerini bağımlılık sırasına koyar. GY-09 tek roadmap aşamasıdır; aşağıdaki sıra yeni alt aşamalar veya ayrı roadmap evreleri oluşturmaz.

- `main` değiştirilmez.
- Mimari karar ve referans belgeleri yalnızca `docs/foundation` üzerinde tutulur; kod değişiklikleri feature branch'inde yapılır.
- Merge, rebase veya force-push yapılmaz.
- Çalışan/queued CI varken yeni CI başlatılmaz.
- Benchmark çalıştırılmaz; bunun için açık kullanıcı izni gerekir.
- Mevcut çalışan sistemler gerekçesiz yeniden yazılmaz.
- GY-08'in açık kalite kapıları GY-09 başarılı diye otomatik kapanmış sayılmaz.

## Uygulama sırası ve tamamlanma kanıtları

### 1. Sözleşme-kod-test eşleştirmesi ve başlangıç doğrulaması

- GY-09 sözleşmesindeki her kabul şartını mevcut implementation, test ve kanıtla eşleştir.
- LocalArea ↔ MacroSample association, WorldSession composition, regional execution isolation, scheduler/receipt ve persistence kapılarının gerçek kod yüzeylerini doğrula.
- Tamamlanmış lifecycle/catch-up data modelini koru; kanıtlanmış eksik veya sözleşme ihlali olmadan yeniden tasarlama.

**Kanıt:** Gereksinim → kod/API → test → kanıt matrisi; açık gap listesi; branch HEAD kaydı.

### 2. Regional lifecycle manager ve invariant'lar

- LocalArea lifecycle kayıtlarını yöneten merkezi, deterministik manager.
- Active / Remote / CatchingUp geçişleri ve geçiş ön koşulları.
- Kararlı kimlik ve canonical iteration/tie-break sırası.
- Geçersiz enum, WorldId uyuşmazlığı, zaman gerilemesi, overflow ve bozuk continuation için fail-closed doğrulama.
- Transaction sınırlarında commit/rollback; yarım bölgesel state publish edilmemesi.

**Kanıt:** Geçiş/invariant unit testleri, invalid-state rejection ve monotonicity testleri.

### 3. Bölgesel state adapter'ları ve LOD policy

- Regional executor'a yalnızca LocalArea-scoped read/write set sunulması.
- Global WorldClock ve global SimulationPipeline'ın bölge başına yeniden çağrılmasının önlenmesi.
- LOD-H/M/L kararlarının sürümlü, deterministik policy üzerinden verilmesi.
- System capability'leri (ExactSequential, ExactBatched, BoundedApproximation, DeferredExactCatchUp) açık ve doğrulanabilir biçimde bağlama.
- Kanıtı olmayan approximate/batched davranış yerine exact sequential veya deferred exact catch-up kullanılması.
- GY-07 bitki yayılımı ve GY-08 world-global ledger için sözleşmedeki global exact once-per-day barrier kararının korunması.

**Kanıt:** Bölgesel izolasyon testleri; global clock advancement olmadığını gösteren test; capability fail-closed testleri; LOD policy determinism testleri.

### 4. Deterministik catch-up ve continuation

- Sabit target WorldTick/calendar snapshot'ı ile catch-up.
- Canonical sistem ve olay sırası.
- Cursor/continuation üzerinden güvenli batch ve restart.
- Aynı aralığın çift commit edilmesini engelleme.
- Günlük/mevsimsel sınırları ve upstream pipeline sırasını koruma.
- Başarısız işlemde son committed authoritative state'i koruma.

**Kanıt:** Exact parity, interrupted/resumed catch-up, repeated invocation, monotonic cursor ve failure rollback testleri.

### 5. Important/Critical olay metadata ve durable receipt

- EventId, producer, LocalArea/World, WorldTick, importance, schema ve deterministic sequence metadata.
- Mevcut scheduler tek zamanlama/dispatch otoritesi olarak kalır.
- Durable receipt/idempotency state'i mevcut persistence participant veya açık adapter üzerinden tutmak.
- Candidate event/state doğrulanmadan publish etmemek; atomic/no-fail swap sınırını korumak.
- Pending Important/Critical event'leri kapasite veya hata halinde sessizce düşürmemek; backpressure/error üretmek.

**Kanıt:** Canonical ordering, duplicate delivery, retry, durable receipt, capacity/backpressure ve atomic publish testleri.

### 6. GY-05–GY-08 entegrasyonu ve global bariyer

- GY-05/06 immutable artifact association ve regional selection.
- GY-07 ecology ve GY-08 resource sistemlerinin authoritative state'lerini GY-09 kopyalamaz.
- Sözleşmede LocalArea'ya bölünmeyen GY-07/08 sistemleri global daily barrier altında bir kez exact yürür.
- Bölgesel sistemler için adapter read/write set ve cross-region dependency sınırları açık olur.
- Önceki aşamaların determinism ve invariant'ları korunur.

**Kanıt:** Combined pipeline integration tests, once-per-day barrier testleri, state-hash/parity ve regression suite.

### 7. Save/Load ve restore

- Mevcut SaveGame/SnapshotParticipant ve WorldSessionSlot composition kullanılır.
- Association/composition fingerprint, lifecycle, CatchingUp continuation, event metadata ve durable receipts serialize edilir.
- GY-07/GY-08 state kopyalanmaz.
- Restore staging session'da validate edilir; cross-participant doğrulama sonrası slot swap.
- Unsupported schema, incomplete continuation ve fingerprint mismatch açık hata verir.

**Kanıt:** Round-trip, interrupted catch-up restore, receipt idempotency, corrupted/incompatible snapshot rejection ve atomic restore testleri.

### 8. Kalite kapıları ve test kapsamı

- Ubuntu Debug ve Release.
- Windows MSYS2 UCRT64 Debug ve Release.
- CMake configure/build ve CTest.
- clang-format ve clang-tidy discovery/scope kontrolü; yeni GY-09 dosyalarının kapsama dahil olduğunu doğrulama.
- Test-first unit, integration, determinism, isolation, persistence, failure/recovery ve regression senaryoları.
- Workflow branch filters ve kalite dosyası keşfi GY-09 feature branch'i kapsamalı.

**Kanıt:** Her platform/configuration sonucu, format/tidy raporu, commit SHA ile ilişkili workflow kaydı ve test sonuçları.

### 9. Benchmark harness ve bellek kanıtı (çalıştırma izne bağlı)

- Small 128×64, Medium 512×256 ve Large 2048×1024 profilleri.
- All-LOD-H, mixed LOD, deactivation/reactivation, short/medium/long catch-up, event density ve Save/Load.
- GY-05–GY-08 combined pipeline ile çalışma sayısı, throughput/latency, catch-up cost, queue size, serialization size ve peak RSS.
- 4 GiB hedefi combined process peak RSS üzerinden değerlendirilmeli.
- CI veya farklı donanım proxy sonuçları fiziksel hedef makine ölçümü gibi sunulmamalı.
- Harness/rapor formatı hazırlanabilir; benchmark çalıştırma için ayrıca açık onay gerekir.

**Kanıt:** Reproducible benchmark configuration, sonuç raporu, commit/seed/config eşlemesi, memory-budget assessment ve approximation varsa hata/invariant raporu.

### 10. Kabul ve kapanış kaydı

- Her teknik sözleşme maddesi için kanıt bağlantısı.
- CI, test, format/tidy, determinism, persistence ve benchmark durumları.
- Açık sınırlamalar, unsupported capabilities, deferred gates ve GY-08 devralınan kapılar.
- Resmî kabul yalnızca tüm zorunlu kapılar kanıtlandıktan sonra; eksik kanıt varsa açık kabul verilmez.

**Kanıt:** GY-09 acceptance/closure record; son uygulama commit SHA ve workflow/artifact bağlantıları.

## Bağımlılık grafiği

```mermaid
flowchart TD
  A[1. Gereksinim-kod-test eşleştirmesi] --> B[2. Lifecycle manager]
  B --> C[3. Regional adapter ve LOD policy]
  C --> D[4. Deterministik catch-up]
  D --> E[5. Event metadata ve durable receipts]
  E --> F[6. GY-05–GY-08 entegrasyonu]
  F --> G[7. Save/Load ve restore]
  G --> H[8. Kalite kapıları ve test]
  H --> I[9. Benchmark ve bellek kanıtı - izin gerekli]
  I --> J[10. Kabul ve kapanış]
```

## Resmî kabul şartı

GY-09; authoritative state sahipliği, deterministik lifecycle/LOD/catch-up, olay kaybı ve çift teslimatının önlenmesi, GY-05–GY-08 entegrasyonu, persistence/restore, dört platform CI ve statik kalite kontrolleri, benchmark/bellek kanıtları ve açık sınırlamalar raporlandığında teknik kabul için hazırdır. Planın varlığı veya CI'nın tek başına yeşil olması tamamlanma/kabul kanıtı değildir.

## İlerleme güncelleme ilkesi

Bu belge plan olarak kalır; implementation status, test/CI/benchmark sonuçları ve acceptance evidence ilgili kabul/kapanış kaydında güncellenir. Plan tamamlanmış işi yanlışlıkla açık veya açık işi tamamlanmış göstermemelidir.
