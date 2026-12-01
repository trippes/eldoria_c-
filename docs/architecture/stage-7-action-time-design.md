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

Her aksiyon bir veya daha fazla kararlı kanal talep eder. Varsayılan critical interruption politikası `continue_action`'dır; bir aksiyon kritik olayda kesilmek istiyorsa tanımı açıkça `interrupt` seçmelidir. Varsayılan kanal kapasitesi aktör başına 1'dir; kapasite açıkça artırılabilir. Kapasiteyi aşan istek deterministik biçimde reddedilir. Farklı kanallar paralel çalışabilir. Kritik olay kesintisi TimeSkipController critical sınıflandırmasından ayrıdır: action definition `interrupt` seçmişse due-event aksiyon fazından önce, post-event ise post fazında interrupted yapar; `continue_action` etkilenmez.

## Pipeline transaction ve zaman atlaması

`ActionSystemPipeline`, mevcut `ScheduledEventPipeline` üzerine ince adaptördür ve yedi faz sırasını değiştirmez. ActionSystem `eldoria.action-system` kararlı sistem kimliğiyle `actions_and_activities` fazına kaydedilir; aynı fazdaki diğer sistemlerle `(priority, stable_id)` sırasını paylaşır. ActionSystem yalnızca bu fazda çalışır. `ActionSystemPipeline` kendi WorldInstance saatini binding olarak bildirir; SimulationRuntime farklı bir WorldClock ile kurulmayı reddeder. Sabit aksiyon hedefleri `next_scheduled_tick()` segment sınırına katılır; TimeSkipController aynı tick-by-tick Runtime yolunu kullanır.

Her tick'in `input_command_boundary` fazında ActionSystem, aktör kayıtları, kanal kapasiteleri, aksiyon örnekleri, komut kuyruğu, terminal outbox ve kimlik/komut sayaçlarını kapsayan bir checkpoint alır. Due-event, world-state ve actor fazlarındaki ActionSystem mutasyonları aynı tick içinde sonraki fazlarca görülebilir; ancak herhangi bir faz başarısız olursa checkpoint no-throw swap ile geri yüklenir. Tick öncesinde kabul edilmiş komutlar retry için korunur; başarısız tick sırasında oluşturulan aksiyonlar, aktör kayıtları ve terminal komutlar geri alınır. Terminal outbox drain işlemi tick transaction'ı boyunca yasaktır.

Aksiyon fazı committed map'in staging kopyasını işler. Scheduler/world commit callback başarılı olduktan sonra staged aksiyon durumu no-throw swap ile yayımlanır ve tick checkpoint'i bırakılır. Commit başarısız olursa ActionSystem checkpoint'i geri yüklenir ve Runtime fail-stop kalır; scheduler/world commit'in olası harici etkileri otomatik tekrar edilmez. Aksiyon fazı hazırlandıktan sonra callback/reentrant ActionSystem mutasyonu reddedilir.

## Hata ve determinizm

Aktörler ve aksiyonlar sıralı map, komutlar kararlı eklenme sırasıyla işlenir. Pointer adresi veya unordered container sırası kullanılmaz. Stale actor bir sonraki tick'te açık `failed/actor_not_registered` sonucu üretir. Değişken progress callback'i deterministik ve dış yan etkisiz olmalıdır; harici yan etkiler rollback edilemez. UI, ses, persistence ve belirli gameplay davranışları kapsam dışıdır.

## Test kapsamı

Catch2 testleri tanım doğrulaması, kimlik ve instance izolasyonu, 1 tick ve çok tick sabit süre sınırları, değişken ilerleme aralıkları, terminal tekilleştirme, kanal kapasitesi, iptal/kesinti, kritik olay, stale actor, callback reentrancy/failure, pipeline rollback/fail-stop, pause, time-skip segment sınırı ve normal/time-skip eşdeğerliğini kapsar. Gerçek sleep, sistem saati ve render FPS kullanılmaz.

## Lifecycle diyagramı

```mermaid
stateDiagram-v2
    [*] --> accepted
    accepted --> running: ilk action fazı
    accepted --> cancelled: iptal komutu
    accepted --> interrupted: açık kesinti komutu
    accepted --> failed: aktör geçersiz
    running --> completed: hedef/ilerleme koşulu
    running --> interrupted: açık kesinti veya critical policy
    running --> cancelled: iptal komutu
    running --> failed: callback/ilerleme hatası
    completed --> [*]
    interrupted --> [*]
    cancelled --> [*]
    failed --> [*]
```

Terminal durumlar `completed`, `interrupted`, `cancelled` ve `failed` olarak ayrı tutulur. Terminal duruma geçiş yalnızca bir kez yapılır. Yeniden deneme yeni ActionId gerektirir.

## Veri ve tick sınırı tablosu

| Veri | Sahip | Değişim kuralı |
|---|---|---|
| ActionDefinition | Tanımı sağlayan içerik/sistem | Değişmez; ID, tanım sürümü, payload şema sürümü, süre modeli ve kanallar |
| ActionPayload | ActionInstance | Payload şema sürümü tanımla eşleşir; byte içeriği değer olarak saklanır |
| ActionInstance | ActionSystem | ActorId, ActionId, lifecycle, başlangıç/hedef tick, progress ve terminal nedeni |
| ActionTerminalEvent | ActionSystem outbox | Yalnızca başarılı tick commit'inden sonra görünür; ActionId idempotency anahtarıdır |
| Action command sequence | ActionSystem | Monoton uint64; aynı tick komut sırası; taşma/sarım yok |

Sabit süreli aksiyon için hedef:
`target_tick = checked_add(start_tick, duration_ticks)`.
Aksiyon T tick'inde kabul edilirse ilk `actions_and_activities` yürütmesi T→T+1 aralığını işler. 1 tick süreli aksiyon T+1 commit'inde tamamlanır. Hedef tick'in bir tick öncesinde running, hedef tick'te terminal olması test edilir.

Değişken ilerleme callback'i her tick'te `from_tick`, `to_tick`, mevcut progress, ActorId/ActionId ve salt okunur payload byte span'ı alır. Span yalnızca callback süresince geçerlidir; saklanamaz. Callback monoton progress ve tamamlanma kararını döndürür. Azalan progress, açık callback failure veya exception aksiyonu failed yapar.

## Deterministik komut ve kanal politikası

ActionId artan sırada aksiyon örneklerini değerlendirir. İptal/kesinti komutları ayrı monoton command sequence ile sıralanır; aynı ActionId için aynı tick'te birden çok terminal komut varsa ilk sequence kazanan terminal sonucu belirler. Sequence tükenmesi komutu reddeder.

Kanal kapasitesi aktör başına tanımlanır. Varsayılan kapasite 1'dir. Bir aksiyonun talep ettiği bütün kanallar kabul anında doğrulanır; herhangi bir kanal doluysa istek deterministik ret alır. Farklı kanallar eşzamanlı çalışabilir. Otomatik öncelik, sessiz iptal veya örtük kuyruklama yoktur.

## Pipeline ve transaction akışı

```mermaid
sequenceDiagram
    participant R as SimulationRuntime
    participant P as SimulationPipeline
    participant E as ScheduledEventPipeline
    participant A as ActionSystem
    participant W as WorldClock
    R->>P: execute_tick(T to T+1)
    P->>E: due events / world phases
    P->>A: actions_and_activities
    A->>A: prepare staged action state
    P->>E: post-simulation events
    P->>P: validation
    P->>E: commit callback + scheduler commit
    P->>A: no-throw staged swap
    P->>W: successful commit sonrası T+1
```

`ActionSystemPipeline` yedi fazı değiştirmez; `eldoria.action-system` kimliğiyle actions fazına kayıt olur. Aynı fazdaki sistemler mevcut `(priority, stable_id)` düzenini paylaşır. Runtime, pipeline'ın WorldClock binding'i ile verilen WorldClock'un aynı olmasını constructor'da doğrular. Böylece başka instance saatinin yanlışlıkla ilerletilmesi reddedilir.

Tick başında alınan ActionSystem checkpoint'i tüm yedi faz boyunca geçerlidir. Faz hatasında checkpoint geri yüklenir; tick öncesi kabul edilmiş komutlar ve sayaçları korunur, tick sırasında olay/diğer sistemlerce eklenen aksiyonlar ve komutlar geri alınır. Commit hatasında da ActionSystem checkpoint'i geri yüklenir, Runtime fail-stop kalır ve otomatik retry yapılmaz. Başarılı commit'te ActionInstance map'i ve terminal-event outbox no-throw swap ile yayımlanır ve checkpoint bırakılır. Tüketici outbox'ı açıkça drain eder; terminal bildirimi aynı tick'in post fazı kapanmışsa sonraki uygun scheduler tick'ine eklenir.

## Zaman atlama ve kritik olay

Sabit süreli accepted/running aksiyonların en erken hedef tick'i `ActionSystemPipeline::next_scheduled_tick()` üzerinden TimeSkipController segment sınırı olur. Zaman atlaması her tick'i aynı Runtime/pipeline yolundan geçirir. Değişken süreli aksiyonlar tick-by-tick ilerler. Kritik due event action fazından önce kesinti politikası uygulayabilir; kritik post event action fazında ilerlemiş durumu aynı tick'in post-event sınırında keser. Her iki sonuç da aynı tick commit'iyle atomik biçimde yayımlanır.

## Açık kapsam sınırı

ActionTerminalEvent outbox bu aşamada in-memory bildirim sınırıdır; save/load ve outbox persistence Aşama 8 kapsamındadır. Outbox tüketicisinin event'i scheduler'a yönlendirmesi gerekir; ActionSystem UI, ses, ödül veya dış sistem yan etkisi üretmez. Değişken callback'in deterministikliği ve yakaladığı bağımlılıkların yaşam süresi API sözleşmesidir; statik olarak garanti edilemez.
