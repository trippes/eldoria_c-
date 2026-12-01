# Aşama 7 — Aksiyon Zaman Altyapısı Teknik Kabul Kaydı

- Depo: `trippes/eldoria_c-`
- Çalışma dalı: `feature/world-time-core`
- Plan başlangıç commit'i: `fa8469434619ebfca25828c837d8441b49405776`
- Dört platform CI'siyle doğrulanan kod/test commit'i: `d80ff06ea42b24704f9a8f97e4310bd937b9ce3c`
- Plan başlangıç commit'inden bu kod/test commit'ine kadar 23 commit vardır. Kabul kaydı daha sonra yalnızca kanıt/provenance doğruluğu için güncellenmiştir; bu dokümantasyon düzeltmesi kaynak kodu değiştirmez.
- Tarih: 2026-12-01
- Teknik durum: **Uygulama, otomatik testler, dokümantasyon ve zorunlu CI tamamlandı**
- Resmî aşama kapanışı: Kullanıcı onayı bekliyor

## 1. Sonuç

Aşama 7'nin ActionSystem altyapısı, Aşama 1–6 zaman çekirdeğini değiştirmeden mevcut WorldClock, SimulationRuntime, SimulationPipeline, ScheduledEventPipeline ve TimeSkipController sözleşmeleri üzerine eklendi.

ActionSystem her WorldInstance için tek örnekle sınırlandırıldı. ActionSystem kendi saatini üretmez ve WorldClock'u ilerletemez. Tick ilerlemesi yalnızca SimulationRuntime tarafından, mevcut yedi fazlı pipeline üzerinden yapılır. Aksiyonlar `actions_and_activities` fazında kararlı sistem kaydı olarak yürütülür.

Oyuncu ve NPC aksiyonları aynı ActorId/ActionId ve lifecycle sözleşmesini kullanır. Sabit süreli aksiyonlar checked-add ile hesaplanan hedef WorldTick'te tamamlanır. Değişken süreli aksiyonlar her tick'in açık `[from_tick, to_tick]` aralığını işler. ActionDefinition tanım sürümü ve payload şema sürümü taşır; ActionInstance payload'ı doğrulanmış şema ile saklar.

## 2. Teslim edilen mimari

- `ActionDefinition`: immutable aksiyon tanımı, kararlı ASCII kimliği, tanım sürümü, payload şema sürümü, süre modeli, kanal talepleri ve kritik kesinti politikası.
- `ActionInstance`: ActorId/ActionId, lifecycle, başlangıç/hedef tick, son işlenen tick, progress, payload ve terminal neden.
- `ActionSystem`: WorldInstance başına tek örnek; aktör/aksiyon kayıtları, kanal kapasitesi, kararlı command sequence, terminal sonuç outbox'ı.
- `ActionSystemPipeline`: ActionSystem'i mevcut yedi fazlı pipeline'ın `actions_and_activities` fazına `eldoria.action-system` kimliğiyle bağlar.
- `SimulationPipeline::world_clock_binding`: pipeline'ın saat sahipliğini bildirir.
- `SimulationRuntime`: farklı WorldClock'a bağlanmış ActionSystemPipeline ile kurulmayı reddeder.
- `ScheduledEventPipeline::next_scheduled_tick`: virtual hale getirildi; ActionSystemPipeline sabit aksiyon hedeflerini TimeSkipController segment sınırlarına ekler.

### Lifecycle

`accepted → running → completed | interrupted | cancelled | failed`

Terminal durumlar birbirinden ayrıdır ve ikinci kez çalıştırılamaz. Terminal geçişler ActionId idempotency anahtarıyla, başarılı tick commit'inden sonra bir kez ActionTerminalEvent outbox'ına yayımlanır. Outbox açıkça drain edilir; tüketici, aynı tick'in post-event fazı kapanmış olabileceği için bildirimi bir sonraki uygun scheduler tick'ine eklemelidir.

Kritik olay kesintisi varsayılan değildir. ActionDefinition varsayılan olarak `continue_action` kullanır; kesilmesi gereken aksiyon `interrupt` politikasını açıkça seçer. Due-event kesintisi action fazından önce, post-event kesintisi ise aynı tick'in post-event sınırında uygulanır.

### Determinizm ve hata güvenliği

- ActorId sıfır olamaz; bir WorldInstance içinde unregister edilen ActorId tekrar kullanılamaz.
- ActionId ve terminal komut sequence sayaçları uint64 sınırında sarılmaz; tükenme açıkça reddedilir.
- Aynı aktörün kanal çakışmaları varsayılan kapasite 1 ile deterministik olarak reddedilir. Açık kapasite artırımı farklı kanallarda paralel aksiyona izin verir.
- Aynı tick'teki terminal komutlar monoton command sequence ile sıralanır.
- Faz hatasında ActionSystem staging ve terminal outbox değişiklikleri geri alınır; kabul edilmiş komutlar retry için korunur.
- Commit hatasında staged aksiyon durumu yayımlanmaz; Runtime fail-stop kalır ve otomatik tekrar yapılmaz.
- Callback reentrancy, progress gerilemesi, callback failure/exception ve kayıtlı olmayan aktör durumları açıkça ele alınır.
- ActionSystem tick lifecycle metotları yalnızca ActionSystemPipeline tarafından çağrılabilir.

## 3. Test doğrulaması

Yeni Catch2 test dosyası: `tests/simulation/action_system_tests.cpp`

**34 yeni test** · **161 toplam CTest**

34 yeni test; tanım/payload doğrulaması, kimlik güvenliği ve taşma, WorldInstance izolasyonu, tek ActionSystem yaşam döngüsü, sabit/değişken süre sınırları, terminal tekilleştirme, kanal kapasitesi, komut sıralaması, critical interruption, stale actor, callback güvenliği, rollback/fail-stop, pause, time-skip segment sınırı ve normal/time-skip eşdeğerliğini kapsar.

Aşama 6 kabul kaydındaki 127 test korunmuştur. Yeni 34 test ile toplam CTest sayısı 161'dir. Zaman testleri gerçek sleep, sistem saati veya render FPS kullanmaz.

## 4. Zorunlu CI

**4/4 yapılandırma başarılı**

Son doğrulanan dal HEAD'i `d80ff06ea42b24704f9a8f97e4310bd937b9ce3c` için GitHub Actions çalışması:

[C++ CI — Run 46729138779](https://github.com/trippes/eldoria_c-/actions/runs/46729138779)

| Yapılandırma | Configure | Build | CTest |
|---|---|---|---:|
| Ubuntu Debug | Başarılı | Başarılı | 161/161 |
| Ubuntu Release | Başarılı | Başarılı | 161/161 |
| Windows MSYS2 UCRT64 Debug | Başarılı | Başarılı | 161/161 |
| Windows MSYS2 UCRT64 Release | Başarılı | Başarılı | 161/161 |

Tüm dört iş başarılı sonuçlandı. Sonuçlar ilgili commit'in CI kayıtlarından doğrulandı.

## 5. Dokümantasyon ve araç doğrulaması

- `docs/architecture/stage-7-action-time-design.md`: mimari, lifecycle diyagramı, tick semantiği, deterministik komut/kanal politikası, pipeline transaction akışı, time-skip ve açık kapsam sınırları.
- Bu kabul kaydı: uygulama, test, CI ve açık sınırlar.
- Context7 ile Catch2 v3 `Catch2::Catch2WithMain`/`catch_discover_tests`, CMake/CTest `include(CTest)` ve `add_test`, ayrıca C++20 `std::span` ve `std::map::swap` sözleşmeleri kontrol edildi.

**Bağımsız denetim notu:** Bu oturumda Superpowers aracı/bağımsız reviewer ajanı erişilebilir değildi. Dolayısıyla Superpowers denetimi veya bağımsız denetim yapılmış gibi raporlanmıyor. Bunun yerine aynı oturumda uygulamadan ayrı bir son teknik gözden geçirme yapıldı; bulunan WorldClock binding, ActionSystem yaşam döngüsü, terminal outbox rollback, critical interruption varsayılanı ve dokümantasyon doğruluğu konuları düzeltildi ve son dört platform yapılandırmasında yeniden doğrulandı.

## 6. Açık sınırlar

- ActionTerminalEvent outbox bellek içidir. Outbox tüketicisi bildirimi bir sonraki uygun scheduler tick'ine yönlendirir. Save/load ve outbox persistence Aşama 8 kapsamındadır.
- Değişken progress callback'lerinin deterministik ve dış yan etkisiz olması sözleşmedir; callback'in yakaladığı bağımlılıkların ömrü ActionDefinition/ActionSystem'den uzun olmalıdır.
- Bu aşama altyapı sağlar; uyku/dinlenme, crafting, kaynak toplama, inşa, savaş/sağlık, NPC AI, ekonomi, UI/HUD ve persistence davranışı eklemez.
- Uzun süreli aksiyonların en erken sabit hedef tick'i üst seviye koordinatörün TimeSkipRequest kararı için sunulur; ActionSystem kendi başına zaman atlaması başlatmaz.

## 7. Dal ve kapanış disiplini

Çalışma yalnızca `feature/world-time-core` üzerinde yürütüldü. Plan başlangıç commit'inden CI ile doğrulanan kod/test commit'ine commit zinciri 23 commit ilerledi; kabul kaydının kanıt/provenance düzeltmesi daha sonra ayrı bir dokümantasyon commit'i olarak yapıldı; karşılaştırmada silinen dosya yoktur. Merge, rebase, cherry-pick, force push veya başka dala geçiş yapılmadı. `main` dalına yazılmadı.

Kullanıcı yerel çalışma ağacında değişiklik olmadığını ve doğru dalda bulunduğunu doğruladı. GitHub bağlantısı uzak dalı doğrulayabildi; yerel checkout HEAD/SHA'sı bu bağlantıdan bağımsız olarak okunmadı.

**Aşama 7 teknik çıkış kapıları tamamlanmıştır.** ADR-0006 gereği resmî kapanış, sonraki aşamaya geçiş ve Aşama 8'in başlatılması kullanıcı onayı olmadan yapılmayacaktır.
