# GY-09 — Uygulama Öncesi Tasarım Netleştirmesi

- Sözleşme: stage-9-hybrid-simulation-contract.md v1.1
- Durum: Tasarım kararları ve test-first kapıları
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
