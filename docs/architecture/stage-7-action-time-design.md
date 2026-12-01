# Aşama 7 — Aksiyon Zaman Altyapısı Teknik Tasarımı

- Durum: Uygulama tasarımı
- Tarih: 2026-12-01
- Dal: `feature/world-time-core`

## Mimari ve sahiplik

`ActionSystem` bir `WorldInstance` referansıyla oluşturulur ve yalnızca o instance'ın aktör/aksiyon kayıtlarını yönetir. Oyuncu ve NPC ayrımı yapılmaz; ikisi de aynı `ActorId` ve API sözleşmesini kullanır. `ActionDefinition` immutable metadata, `ActionInstance` ise runtime lifecycle/progress ve şeması tanımla eşleşen payload kaydıdır. Payload şema sürümü doğrulanır; snapshot API payload değerini kopya olarak sunar. Tanımlar `shared_ptr<const ActionDefinition>` ile paylaşılır.

## Kimlik ve lifecycle

`ActorId` ve `ActionId` ayrı strong type'lardır; sıfır geçersizdir. ActorId instance içinde kaydedilir. ActionId ActionSystem tarafından monoton uint64 sayaçla üretilir; sarım ve yeniden kullanım yoktur. Lifecycle `accepted → running → completed | interrupted | cancelled | failed` şeklindedir. Terminal durumdan tekrar çalışma veya ikinci terminal geçiş yoktur. İptal/kesinti komutları monoton uint64 command sequence ile sıralanır ve bir sonraki action fazında uygulanır. Sequence tükenmesi açıkça reddedilir; sarım yoktur.

## Tick semantiği

Komut WorldTick T'de kabul edilir. Sabit süreli aksiyonun hedefi checked-add(T, duration) olur. T→T+1 tick'inin `actions_and_activities` fazında ilerleme yapılır; bir tick süreli aksiyon T+1 commit'inde tamamlanır. Değişken süreli callback yalnızca `from_tick`, `to_tick`, mevcut progress ve kararlı kimlikleri alır; gerçek zaman/FPS/sistem saati erişimi yoktur. Progress gerileyemez.

## Çakışma ve kesinti

Her aksiyon bir veya daha fazla kararlı kanal talep eder. Varsayılan kanal kapasitesi aktör başına 1'dir; kapasite açıkça artırılabilir. Kapasiteyi aşan istek deterministik biçimde reddedilir. Farklı kanallar paralel çalışabilir. Kritik olay kesintisi TimeSkipController critical sınıflandırmasından ayrıdır: action definition `interrupt` seçmişse due-event aksiyon fazından önce, post-event ise post fazında interrupted yapar; `continue_action` etkilenmez.

## Pipeline transaction ve zaman atlaması

`ActionSystemPipeline`, mevcut `ScheduledEventPipeline` üzerine ince adaptördür ve yedi faz sırasını değiştirmez. ActionSystem `eldoria.action-system` kararlı sistem kimliğiyle `actions_and_activities` fazına kaydedilir; aynı fazdaki diğer sistemlerle `(priority, stable_id)` sırasını paylaşır. ActionSystem yalnızca bu fazda çalışır. `ActionSystemPipeline` kendi WorldInstance saatini binding olarak bildirir; SimulationRuntime farklı bir WorldClock ile kurulmayı reddeder. Sabit aksiyon hedefleri `next_scheduled_tick()` segment sınırına katılır; TimeSkipController aynı tick-by-tick Runtime yolunu kullanır.

Aksiyon fazı committed map'in staging kopyasını işler. Faz hatasında staging atılır, kabul edilmiş komutlar korunur. Scheduler/world commit callback başarılı olduktan sonra staged aksiyon durumu no-throw swap ile yayımlanır. Commit hatasında staged aksiyon durumu yayımlanmaz ve Runtime fail-stop olur. Callback sırasında ActionSystem mutasyonu reddedilir.

## Hata ve determinizm

Aktörler ve aksiyonlar sıralı map, komutlar kararlı eklenme sırasıyla işlenir. Pointer adresi veya unordered container sırası kullanılmaz. Stale actor bir sonraki tick'te açık `failed/actor_not_registered` sonucu üretir. Değişken progress callback'i deterministik ve dış yan etkisiz olmalıdır; harici yan etkiler rollback edilemez. UI, ses, persistence ve belirli gameplay davranışları kapsam dışıdır.

## Test kapsamı

Catch2 testleri tanım doğrulaması, kimlik ve instance izolasyonu, 1 tick ve çok tick sabit süre sınırları, değişken ilerleme aralıkları, terminal tekilleştirme, kanal kapasitesi, iptal/kesinti, kritik olay, stale actor, callback reentrancy/failure, pipeline rollback/fail-stop, pause, time-skip segment sınırı ve normal/time-skip eşdeğerliğini kapsar. Gerçek sleep, sistem saati ve render FPS kullanılmaz.
