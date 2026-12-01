# Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Tasarımı

- Durum: Uygulama tasarımı
- Dal: `feature/world-time-core`
- İlgili plan: [Aşama 6 geliştirme planı](stage-6-event-based-time-skip-plan.md)
- İlgili kararlar: ADR-0005 ve ADR-0006

## 1. Veri sözleşmeleri

`TimeSkipRequest`, isteğin gözlemlenen başlangıç tick'ini, pozitif `duration_ticks` değerini ve isteğe bağlı `requester_id` bilgisini taşır. `make_time_skip_request` saniye, dakika ve saat birimlerini 60 Hz ölçeğinde tamsayı çarpımıyla tick'e dönüştürür. Sıfır süre ve bilinmeyen birim reddedilir; çarpım taşması istisna üretir.

`TimeSkipResult` dört ayrı sonucu bildirir: `completed`, `interrupted_by_critical_event`, `cancelled`, `failed`. Sonuç; başlangıç, hedef ve son başarıyla commit edilmiş tick değerlerini, işlenen segment sayısını ve açıklama/hata metnini taşır.

## 2. Sorumluluk sınırı

`TimeSkipController` istek doğrulama, hedef tick hesabı, olay sınırlarının seçimi, iptal kontrolü ve kritik olay sonrası durma kararını verir. `SimulationRuntime` tek tick yürütmenin ve WorldClock commit'inin tek sahibidir. Controller'ın Runtime içindeki zaman atlama tick yoluna erişimi friend sınırıyla sınırlandırılmıştır; bu yol da normal `step_one_tick` ile aynı ortak `execute_tick` uygulamasını çağırır.

Controller ve Runtime aynı `ScheduledEventPipeline` örneğini kullanmak zorundadır. Ayrı scheduler veya alternatif pipeline kabul edilmez. Runtime pause durumundaysa veya fail-stop olmuşsa zaman atlaması reddedilir. Monoton saat bağlıysa Runtime, istek kabul edilmeden önce son örnekten istek sınırına kadar geçen süreyi bir kez örnekleyerek carry biriktiricisine işler. Bu örnekleme tam tick borcu oluşturursa istek reddedilir; birikmiş borç ve kesirli kalıntı korunur, çağıran normal simülasyonla borcu tüketip yeni başlangıç tick'iyle tekrar istek oluşturur. Yalnızca atlama tamamlandıktan/sonlandığında monoton baseline yenilenir; böylece atlama işleminin kendi duvar saati maliyeti sonraki normal simülasyona ikinci kez eklenmez. İstek öncesinde örneklenmemiş gerçek zaman aralığı kaybedilmez.

## 3. Segmentleme algoritması

Her iterasyonda segment sonu, hedef tick ile scheduler'ın sıradaki Pending olay tick'inin küçük olanıdır. Bir olay mevcut tick'te veya daha önce vadesi geçmiş görünüyorsa en az bir tick yürütülür; mevcut scheduler/pipeline sözleşmesi olayı Due-events fazında ele alır.

Segment içindeki yürütme tick tick yapılır. Her tick aynı yedi pipeline fazını çalıştırır ve ayrı commit edilir. Her commit'ten sonra scheduler tekrar sorgulanır; handler'ın daha erken bir gelecekteki tick'e olay eklemesi mevcut segmenti kısaltır. Bu sürümde toplu ilerleme API'si veya eşdeğerliği kanıtlanmış sistem yoktur; dolayısıyla güvenli varsayılan olan normal tick yürütmesi kullanılır.

## 4. Kritik olay politikası

`ScheduledEventPipeline`, opsiyonel `CriticalEventClassifier` callback'ini Due-events ve Post-simulation events fazlarında her olayın kendi handler'ından hemen önce çağırır. Böylece aynı tick'teki önceki sıralı handler'ların dünya bağlamında yaptığı değişiklikler sonraki olayların sınıflandırmasına yansır. Callback hem `TickContext` hem `EventRecord` alır; çağıran closure, salt okunur oyuncu/dünya bağlamını kullanabilir. Aynı olay türü payload veya dış bağlam nedeniyle farklı sınıflandırılabilir.

Sınıflandırıcı deterministik ve salt okunur olmalıdır. Kritik olay işleyicisi önce normal handler üzerinden çalışır. Aynı fazdaki bütün olaylar dispatch edilir; aynı tick'in Post-simulation events fazı da tamamlanır. Ardından pipeline commit'i ve WorldClock ilerlemesi başarılı olursa controller `interrupted_by_critical_event` sonucu verir. Faz/handler/commit hatası kritik kesilme değildir.

## 5. İptal, hata ve kısmi ilerleme

İptal callback'i her tick commit sınırından önce sorgulanır. Monoton saat baseline'ı atlama öncesi/sonrası yenilendiğinden atlama sırasında geçen gerçek süre normal carry'ye ikinci kez yazılmaz. İptal önceki başarılı tick'leri geri almaz. Faz hatasında ScheduledEventPipeline scheduler checkpoint'ini rollback eder; Runtime saatini ilerletmez ve pending gerçek zaman borcuna dokunmaz. Commit hatasında Runtime fail-stop olur, otomatik retry yapılmaz ve scheduler'ın pre-tick checkpoint'i korunur. Controller bu durumları `failed` olarak raporlar; son başarılı tick önceki commit'te kalır.

## 6. Toplu ilerleme ve eşdeğerlik

Bu aşamada toplu ilerleme uygulanmaz. Her simülasyon sistemi mevcut pipeline'da yalnızca tek tick callback'i sağlar; hiçbir sistem normal tick yürütmesiyle eşdeğer toplu ilerleme garantisi beyan etmemiştir. Bu nedenle zaman atlaması, performans için oyun kuralı atlamak yerine her tick'i normal pipeline'dan geçirir. Eşdeğerlik testleri WorldTick, scheduler olay yaşam döngüsü/snapshot'ı, sistem izi, RNG devam durumu ve kanonik durum hash'ini karşılaştırır.

## 7. Aşama sınırları

Aşama 7'ye bırakılanlar: ActionSystem, oyuncu/NPC faaliyet yaşam döngüsü, uyku/dinlenme/bekleme aksiyonları ve aksiyon kaynaklı zaman atlama istekleri. Aşama 8'e bırakılanlar: TimeSkipRequest/Result persistence, devam eden atlama kaydı, save/load, migration ve yükleme sonrası idempotency. Bu aşamada savaş, sağlık, NPC tehlike kaynakları, UI, SDL3, offline ilerleme ve genel hız çarpanı yoktur.
