# GY-09 — Uygulama Öncesi Tasarım Netleştirmesi

- Sözleşme: stage-9-hybrid-simulation-contract.md v1.2
- Durum: A–E tasarım kapıları CLOSED; uygulama/test kanıtı bekliyor
- Kapsam: Tek GY-09 aşaması; alt aşama/roadmap bölünmesi değildir.

Bu belge sözleşme §17 A–E kapılarını kod öncesi somut tasarım çıktıları olarak netleştirir. Sözleşme ile çelişirse mimari dalda sözleşme/ADR güncellenmeden kod davranışı değiştirilmez.

## Temel karar

GY-09 lifecycle birimi LocalArea'dır; GY-05/06/07/08 authoritative kayıtlarının LocalArea kimliğiyle doğrudan anahtarlanmış olduğu varsayılmaz. LocalArea ile makro örnekler arasındaki ilişki world composition sırasında üretilen ve doğrulanan immutable association üzerinden kurulur. Bölgesel yürütüm global pipeline'ı bölge parametresiyle tekrar çağırmak değildir; sabit hedef zamanla yalnızca bölgesel state slice'larını yöneten adapter sınırıdır.

## Kapı A — Coğrafi sahiplik

**Karar:** Association açık LocalAreaId ↔ MacroSampleKey ilişkisi taşır; kimlikler birbirine cast edilmez. Simülasyona katılan her sample tam bir LocalArea'ya atanır. Unmapped/duplicate/foreign-world sample fail-closed reddedilir. Runtime nearest-neighbour, rounding veya tahminle ilişki kurmaz. Simülasyon dışı sample'lar açıkça exclusion olarak sınıflanır. Association immutable, canonical sıralı, seed/config ve schema ile ilişkilidir.

**Artefakt:** builder/validator kontratı, hata matrisi, canonical hash/serialization, en az bir gerçek dünya fixture'ı.

**Testler:** coverage/cardinality; giriş permütasyonlarında aynı hash; duplicate/unmapped/foreign WorldId reddi; seed/config determinism.

## Kapı B — World composition

**Karar:** eldoria::world::WorldDefinition coğrafi tanım, eldoria::simulation::WorldDefinition takvim/simülasyon konfigürasyonudur; ayrı kalırlar. Composition root WorldId, geography, simulation config, macro artifacts ve association'ı doğrulanmış immutable context'te birleştirir. GY-09 global singleton veya WorldInstance üzerinde varsayılan coğrafi kimlik kullanmaz. Context lifetime ve dependency ownership açık olmalıdır.

**Artefakt:** gerçek composition-root dosya/sınıfı ve ownership grafiği; mismatch/eksik artifact hata matrisi; GY-09 dependency boundary önerisi.

**Testler:** world/seed/config mismatch context'i reddeder; region yalnız validated context ile oluşturulur; lifetime güvenli ownership/value semantics ile korunur.

## Kapı C — Regional execution ve izolasyon

**Karar:** Execution request LocalAreaId, sabit target WorldTick/calendar snapshot ve policy/rule version taşır. Adapter yalnız association ile seçilmiş authoritative state slice'larına erişir. Global pipeline'ı tüm dünyada çalıştırıp sonra filtrelemek yasaktır. WorldClock read-only snapshot'tır; bölgesel yürütüm tick ilerletemez. Cross-region mutasyon explicit deterministic boundary input veya sıralı multi-region transaction gerektirir; ilk sürümde belirsiz yan etki reddedilir. GY-07/08 için authoritative kopya değil, dar regional selection/mutation API adapter'ı tasarlanır.

**Artefakt:** sistem bazında read/write scope, cadence ve capability matrisi; global clock/pipeline call graph; cross-region dependency listesi; Ecology/Resource adapter sınırları.

**Testler:** WorldClock değişmez; A bölgesi catch-up B hash'ini değiştirmez; dış-scope erişim engellenir; aynı request aynı sonuç; global side-effect regional path'ten çağrılamaz.

## Kapı D — Scheduler ve event receipts

**Karar:** Mevcut scheduler tek dispatch/time-order authority'dir; ikinci queue/timeline yok. Metadata adaptörü event'e WorldId/LocalAreaId, producer stable ID, class, schema, payload/ref ve deterministic ordering key bağlar. Processed receipt/sequence, event effect ile aynı atomic commit/persistence sınırındadır. Scheduler'ın mevcut tick/priority/sequence sırası korunur; regional alanlar key'i deterministik genişletir, scheduler sırasını yeniden tanımlamaz. Retry aynı EventId için ikinci effect üretmez. Capacity sorunu sessiz drop değil backpressure/error'dur.

**Artefakt:** mevcut event record/key/API mapping; pending→dispatched→committed/receipt state machine; crash/retry/duplicate/restore/capacity senaryoları.

**Testler:** duplicate dispatch tek effect; effect+receipt atomik; canonical order platformlar arası aynı; önemli pending olaylar sessiz düşmez.

## Kapı E — Snapshot ve transaction

**Karar:** GY-09 mevcut SaveGame/SnapshotParticipant'e katılır; ikinci persistence sistemi yok. Snapshot yalnız commit edilmiş state içerir. CatchingUp ya atomic continuation checkpoint olarak kaydedilir ya da save mevcut transaction kurallarıyla commit sınırına gelir. Restore sırası: world identity/config → authoritative GY state → association/context → lifecycle/event/continuation → invariant validation → publish. Mismatch fail-closed; rollback bölgesel state, receipts ve continuation'ı birlikte kapsar.

**Artefakt:** participant kayıt ve restore dependency sırası; prepare/validate/commit/rollback; Active/Remote/CatchingUp representation; schema mismatch politikası.

**Testler:** round-trip hash; continuation restore sonrası aynı hedefte tek commit; corrupt/mismatch rejection; injected failure tüm bileşenleri önceki commit'e döndürür.

## Ortak kurallar

- Test-first: her kararın fixture/test adı ve invariant'ı tanımlı.
- Pointer, unordered iteration, wall-clock veya thread schedule determinism girdisi olamaz.
- GY-09 GY-05/06/07/08 authoritative state'ini kopyalamaz; lifecycle, association, continuation ve event metadata sahiplenir.
- Her hata kısmi başarıyı dışarı açmaz.
- İlk uygulama single-threaded.
- A–E kapıları tamamlanmadan lifecycle/catch-up/event delivery ana implementasyonu başlamaz. State değiştirmeyen API audit/test harness hazırlığı yapılabilir.

## GY-09 uygulama inceleme promptu

Aşağıdaki prompt GitHub kod dalı ve Context7 doğrulamasıyla kullanılmalıdır. Tasarım kapıları onaylanmadan implementation'a geçiş izni vermez.


## Kopyalanabilir uygulama öncesi denetim promptu

> **Rol:** Eldoria C++ için kıdemli C++20 simülasyon mimarı ve test-first denetçisi. Repo `trippes/eldoria_c-`. GY-09 tek roadmap aşamasıdır; yeni alt aşama yaratma.
>
> **Branch sınırları:** Önce GitHub'da `feature/hibrit-simulasyon` dalının varlığını ve HEAD'ini doğrula. Kod işlemleri yalnız bu feature branch'te; `main` ve `docs/foundation` üzerinde kod değişikliği yapma. Mimari doküman değişikliği gerekiyorsa ayrı öneri olarak raporla, burada docs branch'e yazma. Merge, rebase, force-push yapma. `docs/` klasörünü feature branch'e taşıma.
>
> **Referanslar:** `docs/architecture/stage-9-hybrid-simulation-contract.md` v1.1, bu dosyanın A–E kararları ve ADR-0002. Bunları bağlayıcı kabul et. GY-08'in açık kalite kapılarını GY-09 tamamlandı diye kapatma.
>
> **Görev 1 — gerçek repo denetimi:** Branch üzerinde mevcut LocalArea/Chunk/WorldId/WorldDefinition, MacroGeography sample key, composition root, SimulationRuntime/WorldClock, SimulationPipeline, scheduler event record/order key/snapshot, SaveGame/SnapshotParticipant, GY-07 Ecology ve GY-08 Resources API'lerini gerçek dosya ve symbol referanslarıyla incele. Önceki audit iddialarını varsayma; güncel HEAD'de yeniden doğrula. Context7'yi C++20/CMake/Catch2/CTest veya kullanılan ilgili API dokümantasyonunu doğrulamak için kullan; repo kaynak kodu yerine geçirme.
>
> **Görev 2 — A–E kapılarını uygulanabilir tasarıma indir:** Her kapı için (a) mevcut dosya/symbol, (b) eksik seam, (c) önerilen minimum API/data boundary, (d) ownership/lifetime, (e) hata ve rollback davranışı, (f) test-first senaryoları, (g) bağımlılık ve risk yaz. Tip/namespace adlarını repo kanıtı olmadan uydurma; öneri isimlerini açıkça “öneri” diye etiketle. Özellikle LocalArea↔MacroSample cardinality; geography ve simulation WorldDefinition ayrımı; region-scoped state access; WorldClock advancement yetkisinin yalnız SimulationRuntime'da kalması; cross-region yan etkiler; scheduler ordering + durable processed receipt; snapshot restore/atomicity net olsun.
>
> **Görev 3 — karar ve kapsam:** ExactSequential/DeferredExactCatchUp ilk güvenli varsayılanlar olsun. ExactBatched veya BoundedApproximation için canonical parity/error bound ve invariant kanıtı yoksa uygulama önerme. Global pipeline'ı bölge parametresiyle tekrar çağırma, authoritative GY-07/08 state kopyalama, ikinci scheduler/clock/persistence kurma, paralellik ekleme. Render FPS/kamera bağımlılığı yaratma.
>
> **Görev 4 — test matrisi:** A–E için test adı/fixture, setup, action, assert ve başarısızlık kanıtı içeren tablo üret. Zorunlu senaryolar: unmapped/duplicate/foreign sample; permuted deterministic association; world/config mismatch; regional clock immutability; cross-region isolation; event duplicate/retry/crash-window; pending important event retention/backpressure; snapshot round-trip; catch-up continuation restore; injected failure atomic rollback; GY-07/08 invariants.
>
> **Görev 5 — CI ve çalışma izni:** GitHub Actions'da branch filter, source/test discovery, clang-format ve clang-tidy file list kapsamını incele. Önce Actions'da çalışan run var mı kontrol et; herhangi biri çalışıyorsa yeni CI başlatma. Kullanıcı ayrıca açıkça istemedikçe CI, benchmark veya uzun test başlatma. Hiçbir test sonucunu çalıştırılmadıysa başarılı diye yazma.
>
> **Çıktı biçimi:** 1) denetim bulguları ve path/symbol kanıtları, 2) A–E karar tablosu, 3) minimal API/ownership önerisi, 4) test-first acceptance matrisi, 5) açık riskler ve bilinçli ertelenenler, 6) uygulamaya geçiş kararı: READY veya BLOCKED ve her blocker'ın gerekçesi. READY demek için A–E'nin tümü kod/test tasarımıyla kapanmış olmalı. İlk yanıtında ana lifecycle/catch-up/event implementation yazma; yalnız denetim ve tasarım netleştirmesi yap. Sonrasında uygulama için ayrı açık onay bekle.


## 5. A–E mimari kapılarının kesin çözümü — v1.0

- Karar durumu: **Tasarım kapıları kapatıldı.**
- Kod durumu: **Uygulanmadı.** Bu bölüm kod/test başarısı veya GY-09 teknik kabulü iddiası değildir.
- Bağlayıcılık: Bu bölüm, §17'deki belirsiz kalan uygulama sınırlarını somutlaştırır. Teknik sözleşmeyle çelişki halinde sözleşmenin §18 uzlaştırması geçerlidir.

### 5.1 Kapı A — LocalArea ↔ MacroSample association

**Girdi ve kimlik**

- **MacroSampleKey = (WorldId, sample_index)**; sample_index row-major uint64 indeksidir. LocalAreaId ile indeks arasında cast veya aritmetik ilişki kurulmaz.
- Builder girdisi, tek bir doğrulanmış coğrafi WorldDefinition ve onun ancestor zinciriyle aynı WorldId'ye bağlandığı doğrulanmış LocalArea geometrileridir. Çünkü mevcut LocalAreaRecord tek başına WorldId taşımaz; WorldId ancestor doğrulamasından gelir.
- Her sample geometrisi yalnızca mevcut **MacroGeography::sample_bounds(column,row)** ile elde edilir. Bu API yarı açık GridBounds döndürür; yeni koordinat bölme/yuvarlama algoritması yazılmaz.

**Builder algoritması**

1. MacroGeography ve coğrafi WorldDefinition doğrulanır; world_id, world_bounds, columns × rows tutarlılığı kontrol edilir.
2. LocalArea kayıtları LocalAreaId artan sırada normalize edilir; sıfır/tekrarlı ID, geçersiz bounds, dünya dışı bounds, yanlış ancestor/WorldId veya kardeş geometrilerde overlap reddedilir.
3. Her row-major sample için sample_bounds alınır. Sample açık exclusion listesinde ise hiçbir LocalArea'ya atanamaz. Değilse:
   - sample bounds'u tamamen kapsayan tam bir LocalArea bulunmalıdır;
   - iki veya daha fazla kapsayan LocalArea duplicate ownership hatasıdır;
   - hiçbir LocalArea sample'ı kapsamıyorsa unmapped hatasıdır;
   - sample bir LocalArea ile kesişiyor ancak tamamen onun içinde kalmıyorsa straddling hatasıdır.
4. Her sample tam olarak bir sonuç alır: Owned(LocalAreaId) veya açık Excluded(reason_code). Sessiz varsayılan exclusion yoktur.
5. Çıktı sample index artan sırada saklanır. Canonical bytes; schema, WorldId, seed, macro schema/config schema, bounds, grid dimensions, her sample index ve owner/exclusion kodunu little-endian sabit genişliklerle içerir. Hash canonical bytes üzerinden hesaplanır.
6. Girdi LocalArea sırası veya exclusion girdisinin sırası sonucu değiştiremez. Builder immutable association üretir; runtime'da nearest-neighbour veya tahmin yapılmaz.

**Kabul hata matrisi:** duplicate LocalArea ID, duplicate owner, unmapped sample, foreign WorldId/ancestor, invalid bounds, partial/straddling sample, exclusion-owner çakışması, eksik/tekrarlı sample index ve hash mismatch ayrı hata kodlarıyla reddedilir. Bir LocalArea'nın makro çözünürlüğü nedeniyle hiç sample almaması tek başına hata değildir; o LocalArea GY-09 makro simülasyon kapsamına katılmaz ve bu durum composition raporunda görünür.

### 5.2 Kapı B — World composition ve sahiplik

Yeni bir WorldManager veya ikinci WorldInstance oluşturulmaz. Composition root, mevcut WorldSession etrafında doğrulanmış bir Gy09WorldContext/composition nesnesidir (isim önerisidir).

Composition girdileri:
- eldoria::world::WorldDefinition: coğrafi WorldId, WorldBounds ve chunk dimensions;
- eldoria::simulation::WorldDefinition: mevcut takvim/simülasyon tanımı; coğrafi tanımın yerine geçmez;
- immutable shared_ptr<const ...> generation artifacts: MacroGeography ve ClimateBiomes;
- doğrulanmış LocalArea ancestor/geometry kayıtları ve A kapısının immutable association'ı;
- GY-07 species catalog ve GY-08 resource catalog sürüm/hash kimlikleri;
- canlı oturumun authoritative EcologyState ve NaturalResourceWorld nesneleri için tek sahiplik noktası.

**Composition fingerprint** en az WorldId, world bounds, macro columns/rows, seed, generation/macro/climate schema sürümleri, macro content/metadata hash, climate content/metadata hash, association schema/hash, ecology schema/catalog hash ve resource schema/catalog hash içerir. Bir artifact'in world, seed, bounds, dimensions veya upstream hash'i uyuşmazsa composition fail-closed reddedilir.

WorldSession coğrafi artifact'leri ve mutable GY-07/08 state'i value-copy ile çoğaltmaz. Immutable generation artifacts shared-const olarak tutulur; mutable authoritative state tek session-owned state container'da yaşar. Pipeline callback'leri yalnız bu session-owned nesnelere referans verir ve callback/pipeline lifetime'ı session lifetime'ını aşamaz. WorldInstance yalnız simulation WorldDefinition ve WorldClock sorumluluğunu korur.

Yeni oturum için önerilen seam WorldSession::create(...); restore için mevcut WorldSession::restore(...) aynı doğrulanmış composition girdisini kullanır. WorldSessionSlot yalnız tam oluşturulmuş/restore edilmiş staging session'ı publish eder. Eksik artifact, catalog mismatch, farklı WorldId/seed/config veya association fingerprint mismatch publish öncesinde hata üretir.

### 5.3 Kapı C — Bölgesel yürütüm, GY-07/08 sınırı ve saat otoritesi

**Kritik kapsam kararı:** GY-07 Ecology ve GY-08 NaturalResources v1'de LocalArea başına bölünmez. Bu bir eksik adapter varsayımı değil, mevcut kodun gerçek veri bağımlılıklarına dayalı bağlayıcı v1 sınırıdır:

- EcologyState tek dünya çapında day/season accumulator taşır; bitki yayılımı cardinal komşu macro sample'lara geçebilir. Tek LocalArea güncellemesi komşu LocalArea state'ini etkileyebilir.
- NaturalResourceWorld günlük ledger sequence/chain hash ve last-processed-day taşır; günlük cycle tüm world stock/ledger bütünlüğünü birlikte doğrular ve günceller.

Bu nedenle GY-07 ve GY-08, tek dünya günlük bariyerinde her dünya günü **tam bir kez, ExactSequential** çalışır. GY-09 bunları bölgesel state slice'larına ayırmaz, kopyalamaz, filtreleyip tekrar çalıştırmaz ve Remote bölgeler için atlamaz. Bu karar GY-07/08 maliyetini düşürmez; doğruluğu korur. İleride bölgeselleştirme ancak bitki sınır yayılımı ve resource ledger için ayrı canonical partition/merge kanıtıyla yapılabilir.

GY-09 RegionalExecutionContext yalnız LocalArea sahipliği kanıtlanmış, gerçekten bölgesel read/write scope bildiren sistemleri çalıştırabilir. API sözleşmesi:
- request: WorldId, LocalAreaId, sabit target WorldTick/calendar snapshot, policy/rule schema;
- read view: yalnız association tarafından o LocalArea'ya atanmış sample'lar ve açıkça ilan edilmiş read-only komşu girdileri;
- write set: yalnız aynı LocalArea'nın sahip olduğu kayıtlar;
- cross-LocalArea write: v1'de reddedilir; gerekiyorsa açıkça sıralı multi-region transaction veya world-scope system olarak kaydedilir;
- WorldClock yalnız const snapshot olarak verilir. Regional executor'a mutable WorldClock, SimulationRuntime veya tüm dünya SimulationPipeline referansı verilmez.

GY-07/08 günlük bariyeri world-scope bir sistemdir; bölge LOD durumundan bağımsız olarak global tick/calendar cadence'inde bir kez yürür. Bir LocalArea'nın Active olarak yayımlanması için global bariyerin hedef WorldCalendar gününe kadar tamamlanmış olması gerekir. Böylece bölgesel lifecycle ilerlemesi, GY-07/08'in güncel olmayan veya çift işlenmiş state'ini Active bölgeye gösteremez.

### 5.4 Kapı D — Tek scheduler, metadata ve atomik receipt

Mevcut SimulationScheduler tek zamanlama/dispatch otoritesi olarak kalır. EventOrderKey sırası değiştirilmez: scheduled WorldTick, mevcut priority ve scheduler sequence; EventId son kararlı kimlik doğrulamasıdır. Önem sınıfı üretici tarafından mevcut priority alanına deterministik biçimde eşlenir. Producer ID sıralamayı gizlice değiştirmez; metadata/validation alanıdır.

Scheduler'ın EventRecord yapısını gereksizce büyütmek yerine GY-09 metadata sidecar'ı EventId ile anahtarlanır. Metadata en az WorldId, LocalAreaId, stable producer ID, event schema, importance/retention class ve payload/content hash taşır. Pending her önemli olay için metadata zorunludur. Metadata'sı olmayan, farklı world/region'a ait veya aynı EventId için çelişkili kayıt reddedilir.

Receipt kaydı EventId, committed WorldTick, producer ID, effect/result hash ve receipt schema içerir. State machine:
**Pending → Claimed (yalnız tick içi) → Committed + Receipt**.
Claimed kalıcı snapshot'a yazılmaz. Retry/restore sırasında aynı EventId için receipt varsa handler effect'i tekrar uygulanmaz; receipt ile event metadata uyuşmazsa restore fail-closed olur. Pending Important/Critical olay kapasite nedeniyle asla sessiz düşürülmez; schedule/commit backpressure veya açık kapasite hatası üretir.

**Atomik commit seam'i:** Mevcut ScheduledEventPipeline commit callback'inin tek başına state+receipt+scheduler atomicity sağladığı varsayılmaz. Uygulamada transaction-aware commit protokolü eklenir:
1. Scheduler'ın tick checkpoint'i korunur.
2. Claimed event'ler, region state, receipt ledger ve continuation için staging candidate hazırlanır.
3. Candidate scheduler kopyasında claimed EventId'ler complete edilir ve finish_tick çalıştırılır; snapshot/sequence invariants önceden doğrulanır.
4. Staged world state, receipt ledger ve continuation doğrulanır; tüm allocation/throw üretebilecek hazırlık publish öncesinde tamamlanır.
5. Tek-thread commit sınırında yalnız noexcept swap/no-fail publish işlemleri yapılır: authoritative state, receipt ledger ve scheduler candidate aynı görünür commit'te yayımlanır.
6. Hazırlık/validation başarısızsa hiçbir candidate yayımlanmaz; scheduler pre-tick checkpoint ve authoritative state korunur. Commit sonrası dış sistem yan etkisi yapılmaz.

Bu protokol için PreparedTickCommit/transaction object önerilir; publish() noexcept zorunludur. Var olan ScheduledEventPipeline callback'inin içinde önce state'i commit edip sonra scheduler complete() çağırmak kabul edilmez; çünkü complete()/finish_tick() hata verebilir.

### 5.5 Kapı E — SaveGame, participant ve restore

Yeni persistence formatı kurulmaz. GY-09 tek required SnapshotParticipant ailesi altında şu canonical payload'ı saklar:
- composition fingerprint ve association schema/hash;
- LocalArea başına lifecycle state, LOD/capability policy version, last committed WorldTick/day;
- CatchingUp ise sabit target tick, sıradaki system/cadence cursor, continuation schema ve gerekli deterministic accumulator;
- pending event metadata ve processed receipts (scheduler pending event kayıtları SaveGame'in mevcut scheduler alanlarında kalır);
- GY-09 state schema/rule version ve canonical state hash.

GY-07 Ecology ve GY-08 NaturalResources authoritative payload'ları kendi mevcut SnapshotParticipant ailelerinde kalır. GY-09 participant bunların kopyasını tutmaz; yalnız composition/catalog fingerprint ve restore cross-check bilgisi tutar.

Snapshot yalnız tick dışı commit boundary'de alınır. Her snapshot'ta participant payload'ı canlı authoritative session state'inden yeniden üretilir; eski immutable participant payload'ı yeniden kullanılarak stale snapshot oluşturulmaz. Restore sırası:
1. SaveGame ve takvim/world tick doğrulaması;
2. immutable composition ve fingerprint doğrulaması;
3. GY-07/08 authoritative participant restore;
4. association/lifecycle/event metadata/receipt/continuation participant restore;
5. sample ownership, day/tick, pending-event↔metadata, receipt uniqueness ve cross-participant hash doğrulaması;
6. pipeline ve runtime assembly;
7. tüm doğrulamalar başarılıysa WorldSessionSlot staging session swap.

CatchingUp snapshot'ı desteklenir: continuation tam olarak bir sonraki deterministik iş adımını tanımlar. Restore aynı target tick'e devam eder; tamamlanmış adım ikinci kez commit edilmez. Corrupt/unknown required schema veya fingerprint mismatch mevcut active session'ı değiştirmez. WorldSessionSlot'ın staging-then-swap davranışı publish sınırı olarak kullanılır.

### 5.6 Test-first kabul matrisi

| Kapı | Test / fixture (önerilen sabit ad) | İşlem | Zorunlu kanıt |
|---|---|---|---|
| A | LocalAreaMacroAssociation.FullCoverageAndUniqueOwnership | Gerçek MacroGeography fixture'ında bütün katılan sample'ları eşle | Her sample bir owner veya explicit exclusion; duplicate yok |
| A | LocalAreaMacroAssociation.RejectsUnmappedDuplicateForeignAndStraddling | Hatalı LocalArea/exclusion girdileri | Her hata fail-closed ve belirli hata kodu |
| A | LocalAreaMacroAssociation.PermutationHasCanonicalHash | LocalArea ve exclusion sıralarını değiştir | Aynı canonical bytes/hash |
| B | Gy09WorldComposition.RejectsWorldSeedBoundsAndArtifactMismatch | WorldId/seed/bounds/dimension/upstream hash değiştir | Composition publish edilmez |
| B | Gy09WorldComposition.OwnershipLifetimeOutlivesCallbacks | Context/session oluştur, pipeline callback kullan | Callback referansları session yaşamı dışına çıkmaz |
| C | RegionalExecution.DoesNotAdvanceWorldClock | Regional request yürüt | WorldClock aynı tick'te kalır |
| C | RegionalExecution.RejectsOutOfScopeWrites | A bölgesinden B owner sample'ına yazmayı dene | Write set reddedilir, B hash'i aynı |
| C | WorldScopeDailySystems.RunOnceAndPreserveGy07Gy08Parity | Birkaç LocalArea LOD durumunda aynı global gün bariyerini çalıştır | Ecology/resource canonical hash'i baseline ExactSequential ile aynı; gün başına tek çağrı |
| C | RegionalExecution.RejectsImplicitCrossRegionMutation | Boundary-crossing sistem kaydı | Sistem world-scope/multi-region transaction olmadan kaydedilemez |
| D | RegionalEvents.DuplicateDeliveryUsesCommittedReceipt | Aynı EventId'yi retry et | Handler effect bir kez; receipt aynı |
| D | RegionalEvents.EffectAndReceiptCommitTogether | Commit prepare/validation hata enjeksiyonu | State, receipt ve scheduler birlikte eski checkpoint'te kalır |
| D | RegionalEvents.SchedulerCandidateIsValidatedBeforePublish | Candidate complete/finish/snapshot doğrula | Publish sonrası scheduler dış tick boundary'de; çift complete yok |
| D | RegionalEvents.ImportantEventCapacityBackpressure | Kapasiteyi doldur ve Important olay ekle | Sessiz drop yok; açık backpressure/error |
| E | Gy09Persistence.RoundTripPreservesCompositionAndLifecycleHash | Snapshot→restore→snapshot | Canonical GY-09 hash eşit |
| E | Gy09Persistence.CatchingUpContinuationResumesExactlyOnce | Catch-up ortasında snapshot/restore | Aynı hedefte aynı sonuç; adım iki kez commit edilmez |
| E | Gy09Persistence.CorruptOrMismatchedParticipantKeepsActiveSession | Corrupt payload/schema/fingerprint yükle | Load başarısız; active session değişmez |
| E | Gy09Persistence.FailureRollsBackStateReceiptsAndContinuation | Restore/commit failure enjeksiyonu | Üç state ailesi birlikte önceki commit'te kalır |

### 5.7 CMake, Catch2 ve CI doğrulama sınırı

Repo denetiminde CMake 3.25, C++20 target düzeni, Catch2 v3.8.1 FetchContent ve catch_discover_tests kullanımı doğrulandı. Context7'nin güncel CMake/Catch2 belgeleri mevcut proje yaklaşımıyla uyumlu: Catch2 extras modülü CMAKE_MODULE_PATH'e eklenir, include(Catch) çağrılır, test executable Catch2::Catch2WithMain ile bağlanır ve catch_discover_tests(target) ile CTest'e kaydedilir.

Uygulama sırasında GY-09 testleri tek/az sayıda mantıksal test target'ında tests/CMakeLists.txt içine açıkça eklenir. cpp-ci.yml push ve pull_request branch listelerine feature/hibrit-simulasyon eklenir; GY-09 yeni header/source/test dosyaları clang-format ve clang-tidy listelerine eklenir. Benchmark işi ayrı ve opt-in kalır; GY-09 test CI'si benchmark çalıştırmaz. CI workflow dosyasının kendisini paths-ignore ile dışlamak kaldırılır veya bilinçli biçimde düzeltilir; aksi halde yalnız workflow değişikliği CI tetiklemeyebilir.

Actions kontrolünde bu denetim sırasında in_progress run sayısı sıfırdı. Bu yalnız kontrol anının gözlemidir; daha sonra CI başlatılmadan hemen önce tekrar kontrol edilir. Bu çalışma kapsamında test, CI veya benchmark çalıştırılmadı.

### 5.8 Kapı kapanış kararı

A–E için belirsiz mimari seçim kalmamıştır; tasarım kapıları **CLOSED** kabul edilir. Bu, GY-09 kodunun mevcut branch'te bulunduğu veya testlerden geçtiği anlamına gelmez. Uygulama branch'inde A/B association+composition, C regional/global execution boundary, D transactional receipt pipeline ve E live participant/session integration gerçek kod ve testlerle uygulanıp doğrulanmalıdır. Bu ayrım korunarak GY-09 tek roadmap aşaması olarak kalır; alt aşamaya bölünmez.
