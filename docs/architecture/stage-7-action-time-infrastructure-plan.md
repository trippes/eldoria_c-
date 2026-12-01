# Aşama 7 — Aksiyon Zaman Altyapısı Genel Geliştirme Planı

- Durum: Plan
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Hedef dal: `feature/world-time-core`
- Plan başlangıç HEAD'i: `c1ee3dc9f9708be479b5f5b9b09c72e4940966e3`
- Ön koşullar: Aşama 1–6'nın teknik kabulü ve Aşama 6'nın kullanıcı tarafından resmen kapatılmış olması
- Dayanaklar:
  - [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
  - [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)
  - [Dünya Zamanı Çekirdeği — Teknik Tasarım](world-time-core-design.md)
  - [Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Tasarımı](stage-6-event-based-time-skip-design.md)
  - [Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Kabul Kaydı](stage-6-event-based-time-skip-acceptance.md)

## 1. Amaç

Aşama 7'nin amacı, oyuncu ve NPC'lerin süreye bağlı faaliyetlerini aynı dünya zamanı üzerinde yöneten ortak, deterministik ve test edilebilir bir **ActionSystem** altyapısı oluşturmaktır.

Aksiyonlar kendi saatlerini oluşturmaz ve WorldClock'u ilerletmez. Her aksiyon, ilgili World Instance'ın mevcut WorldClock değerine ve SimulationRuntime tarafından commit edilen tick akışına bağlıdır. Aksiyonların ilerlemesi, tamamlanması, kesilmesi ve iptali normal simülasyonun mevcut pipeline sözleşmesi içinde gerçekleşir.

Aşama 6'da tamamlanan TimeSkipController, aksiyonların talep ettiği sürelerin olayları atlamadan ilerletilmesi için kullanılabilir. ActionSystem zaman atlamasını kendi başına yürütmez; zaman atlama isteği üst seviye koordinasyon üzerinden mevcut TimeSkipController'a iletilir. Zaman atlaması sırasında da aksiyonlar aynı pipeline'ın aynı aksiyon fazında ilerler.

Bu aşama; uyku, dinlenme, bekleme, üretim, toplama, işçilik veya başka belirli oyun faaliyetlerinin oyun kurallarını ve kullanıcı arayüzlerini uygulamaz. Öncelikle bu tür faaliyetlerin daha sonra güvenle kurulabileceği altyapı sözleşmesini sağlar.

ADR-0006 gereği Aşama 7 tek ve bütünlüklü geliştirme çalışmasıdır; alt aşamalara bölünmez. Bütün kabul ölçütleri tamamlanmadan Aşama 8'e geçilmez.

## 2. Korunacak mevcut durum ve değişmezler

Uygulama öncesinde uzak dalın HEAD'i, çalışma ağacı/branch hedefi ve CI durumu yeniden doğrulanmalıdır. Bu planın başlangıç HEAD'i yalnızca plan hazırlanırken gözlenen referanstır; uygulama başladığında dal daha ilerideyse güncel HEAD korunur. Geçmiş bu SHA'ya resetlenemez.

Önceki aşamaların dosyaları, testleri, davranışları veya commit geçmişi silinemez, topluca geri alınamaz ya da yeniden yazılamaz. Yalnızca `feature/world-time-core` dalında çalışılır; `main` ve diğer dallar değiştirilmez.

Bağlayıcı değişmezler:

1. Her World Instance için tek dünya zamanı otoritesi `WorldClock`'tur.
2. `WorldClock` değerini yalnızca `SimulationRuntime`, başarılı tick commit sınırında ilerletir.
3. Simülasyon sabit 60 Hz hedefini ve 1 tick = 1/60 oyun içi saniye ölçeğini korur.
4. Biriken tick politikası `carry` olarak kalır; tick borcu sessizce silinemez.
5. Zaman atlaması kesilme politikası `critical` olarak kalır.
6. Aksiyonlar kendi global saatini oluşturamaz, `WorldClock`'u doğrudan veya dolaylı biçimde ilerletemez.
7. Normal simülasyon ve zaman atlaması aynı pipeline fazlarını, olay sıralamasını ve aksiyon kurallarını kullanır.
8. Aksiyonların gerçek zaman, sistem saati, render FPS veya duvar saati üzerinden ilerlemesi yasaktır.
9. C++20, SDL3 bağımsız Core/Simulation katmanları ve Windows/Linux uyumluluğu korunur.
10. `SimulationScheduler` olay kimliği, stable sequence, lifecycle, checkpoint/rollback ve fail-stop sözleşmeleri korunur.
11. `WorldCalendar` salt okunur tick projeksiyonu olmaya devam eder.
12. Bir aksiyonun aynı mantıksal tamamlanma/ödül/sonuç geçişi birden fazla kez uygulanamaz.

Bu kurallarla çelişen bir gereksinim ortaya çıkarsa kodlamadan önce çelişki açıklanmalı ve gerekiyorsa yeni ADR kabul edilmelidir.

## 3. Aşama kapsamı

### 3.1 Kapsama dahil

- World Instance'a bağlı ortak ActionSystem.
- Oyuncu ve NPC için aynı aksiyon sözleşmesi.
- Kararlı aktör ve aksiyon kimlikleriyle aksiyon sahipliği.
- Aksiyon tanımı/türü ile çalışan aksiyon örneğinin ayrılması.
- Aksiyon başlatma isteği, doğrulama ve kabul/ret sonucu.
- Sabit süreli aksiyonların başlangıç/hedef WorldTick üzerinden ilerlemesi.
- Değişken süreli faaliyetler için geçen tick aralığına dayalı ilerleme sözleşmesi.
- Aksiyon yaşam döngüsü: kabul/başlatma, çalışma, tamamlanma, kesilme, iptal ve hata.
- Aksiyonun tamamlanma, kesilme ve iptal sonuçlarının tekilleştirilmesi.
- Aynı aktöre ait eşzamanlı aksiyonların çatışma/kanal politikasını tanımlayan altyapı.
- Aksiyonların `actions_and_activities` pipeline fazına deterministik entegrasyonu.
- Zamanlanmış olaylar ve post-simulation event fazlarıyla kontrollü etkileşim.
- Kritik olayların çalışan aksiyonlara etkisini yöneten açık kesilme politikası.
- Aksiyonların Aşama 6 TimeSkipController ile aynı simülasyon kurallarına göre ilerlemesi.
- Uzun süreli aksiyonların zaman atlama isteğini üst seviye koordinasyona bildirebilmesi.
- Faz hatasında rollback; commit hatasında fail-stop ve otomatik tekrar etmeme davranışı.
- Kontrollü tick kullanan birim, entegrasyon, deterministik ve regresyon testleri.
- Mimari/teknik tasarım, aşama planı ve teknik kabul belgeleri.
- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI.

### 3.2 Kapsam dışı

- Uyku, dinlenme, bekleme, yemek, üretim, toplama, inşa, zanaat, savaş veya görev gibi belirli oyun aksiyonlarının tam oyun kuralları.
- Oyuncu/NPC karar verme, AI planlama ve davranış ağacı.
- Envanter, eşya tüketimi, kaynak/ürün ödülleri ve ekonomi.
- Gerçek hareket/animasyon sistemi ve fizik.
- Savaş, sağlık, açlık, susuzluk, yaralanma ve tehlike sistemleri.
- UI, HUD, bildirim, ses, input cihazı ve SDL3 entegrasyonu.
- Save/load, persistence, migration ve kayıt sürümü entegrasyonu (Aşama 8).
- Offline ilerleme, genel 2x/4x/8x hız çarpanı veya gerçek zaman beklemesi.
- Çok iş parçacıklı ActionSystem yürütmesi.
- Aşama 6'nın toplu ilerleme optimizasyonunu yeniden açmak veya tick-by-tick eşdeğerlik kuralını değiştirmek.

## 4. Mimari yerleşim ve sorumluluklar

### 4.1 ActionSystem

ActionSystem, tek bir World Instance içindeki çalışan aksiyon örneklerinin tek sahibi ve yaşam döngüsü koordinatörüdür. Oyuncu ve NPC ayrımı yapmadan aynı API ve kuralları uygular.

ActionSystem:
- Aksiyonları doğrular ve kabul/ret kararı üretir.
- Çalışan aksiyonları kararlı sırada değerlendirir.
- Aksiyon durum geçişlerini yönetir.
- Süre/ilerleme hesaplarını TickContext ve WorldTick üzerinden yapar.
- Tamamlanma/kesilme/iptal bildirimlerini tekilleştirir.
- Pipeline transaction sınırlarına uyar.
- WorldClock'u değiştirmez ve SimulationRuntime'ın yerine geçmez.

ActionSystem, World Instance başına bağımsız olmalıdır. İki farklı World Instance aynı ActionDefinition verisini paylaşabilse bile çalışan aksiyon örnekleri, kimlik üreticileri ve ilerlemeleri birbirinden ayrıdır.

### 4.2 ActionDefinition ve ActionInstance ayrımı

Aksiyonun değişmez tanımı ile çalışma zamanı örneği birbirinden ayrılmalıdır.

**ActionDefinition** en azından kararlı aksiyon türü kimliği ve sürümünü, süre modelini ve ilgili doğrulama/ilerleme davranışını tanımlamaya elverişli olmalıdır. Tanım verisi çalışma sırasında mutable global state olmamalıdır.

**ActionInstance** en azından:
- Kararlı ve benzersiz ActionId,
- Kararlı ActorId,
- ActionDefinition tür kimliği/sürümü,
- Lifecycle durumu,
- Başlangıç WorldTick'i,
- Sabit süreli aksiyon için hedef WorldTick veya değişken süreli aksiyon için ilerleme durumu,
- Gerekli sürümlü parametre/payload,
- İptal/kesilme/sonuç nedenine ilişkin deterministik metadata

taşıyacak şekilde tasarlanmalıdır.

Kesin alanlar teknik tasarımda mevcut C++ tipleri ve sahiplik sınırlarıyla uyumlu biçimde kararlaştırılır. Pointer adresleri veya hash değerleri kalıcı/kararlı kimlik olarak kullanılamaz.

### 4.3 Actor kimliği ve sahiplik

ActionSystem aktörün tüm oyun varlığını sahiplenmez. Aktör, ActionSystem'e kararlı bir ActorId ve gereken salt okunur/komut arayüzleriyle temsil edilir. Bu aşamada genel Entity/Actor sistemi oluşturulmaz.

ActorId'nin kaynağı, yaşam süresi ve World Instance kapsamı açık olmalıdır. Aynı ActorId'nin farklı World Instance'larda çakışması, instance kapsamı dışında global benzersizlik gerektirmez. Geçersiz veya artık mevcut olmayan aktöre ait aksiyonların davranışı açık sonuç üretmelidir; dangling pointer veya sessiz no-op kabul edilmez.

### 4.4 Pipeline entegrasyonu

Aksiyon ilerlemesi mevcut `TickPhase::actions_and_activities` fazında yürütülür. Yeni bir global zaman fazı veya ikinci aksiyon tick döngüsü oluşturulmaz.

- Input/command boundary'de kabul edilen aksiyon komutları deterministik sırayla işlenir.
- Aksiyon ilerlemesi aynı tick'in action/activity fazında, mevcut TickContext üzerinden yapılır.
- Aksiyon tamamlanma/kesilme olayları mevcut scheduler/pipeline faz sözleşmesine uygun şekilde yayımlanır.
- Post-simulation event sınırı geçildikten sonra aynı tick'e geriye dönük olay eklenemez; mevcut scheduler kuralları korunur.
- Aksiyonların etkileri prepare/evaluate aşamasında geçici tutulur ve tick commit sınırında yayımlanır.
- ActionSystem, SimulationPipeline'ın sabit yedi faz sırasını değiştiremez.

ActionSystem entegrasyonu, pipeline'a kaydedilen sistem callback'leri ve/veya mevcut mimariye uygun açık adaptör üzerinden yapılabilir. Nihai sınıf yerleşimi teknik tasarımda seçilir; pipeline'ın mevcut kararlı sistem sıralaması korunur.

## 5. Aksiyon zaman ve lifecycle sözleşmesi

### 5.1 Sabit süreli aksiyon

Sabit süreli aksiyon, başlangıç WorldTick'i ve hedef WorldTick'i ile temsil edilir. Süre saniye/dakika/saat gibi üst seviye birimden veriliyorsa dönüşüm Aşama 6'daki 60 Hz tamsayı aritmetiği ve taşma denetimiyle uyumlu olmalıdır.

Teknik tasarım şu sınır semantiğini kesinleştirmelidir:
- Aksiyonun hangi pipeline sınırında kabul edildiği,
- Başlangıç tick'inin `TickContext.previous_tick` mi yoksa başka açık bir sınır mı olduğu,
- İlk ilerleme aralığının ne zaman başladığı,
- Hedef tick'te tamamlanmanın hangi fazda gerçekleştiği.

Bu semantik, 1 tick'lik aksiyon ve hedef tick sınır testleriyle doğrulanmalıdır. Bir tick eksik/fazla ilerleme veya aynı tick'te iki kez tamamlama kabul edilmez.

### 5.2 Değişken süreli faaliyet

Değişken süreli faaliyetler yalnızca toplam geçen süreyi varsaymak yerine, her güncellemede açık `from_tick` / `to_tick` aralığı ve gerekli girdiler üzerinden ilerlemelidir.

- İlerleme fonksiyonu deterministik olmalıdır.
- Gerçek zaman, frame delta veya sistem saati alamaz.
- İlerleme miktarı, ilgili faaliyet tanımının belirlediği kurallara bağlıdır; bu aşama belirli üretim/işçilik kuralı tanımlamaz.
- İlerleme durumu taşma ve geçersiz değer kontrollerinden geçmelidir.
- Normal tick ve zaman atlaması aynı ilerleme fonksiyonunu çağırmalıdır.

### 5.3 Lifecycle

Ortak yaşam döngüsü en az şu mantıksal durumları ayırt etmelidir:

- **accepted/queued:** Başlatma isteği doğrulandı ve sıraya alındı; henüz çalışma başlamamış olabilir.
- **running:** Aksiyon dünya tick'leri üzerinden ilerliyor.
- **completed:** Hedef koşulu başarıyla sağlandı.
- **interrupted:** Dış/oyun olayı aksiyonu kesintiye uğrattı; kesinti nedeni raporlandı.
- **cancelled:** Yetkili aktör/komut tarafından iptal edildi.
- **failed:** Teknik veya tanımlı işlem hatası oluştu.

Uygulama bu durumları ayrı enum değerleriyle veya eşdeğer açık sonuç modeliyle temsil edebilir; ancak birbirine karıştırmamalıdır. Terminal durumdan tekrar running'e geçiş yasaktır. Yeniden deneme gerekiyorsa yeni ActionInstance/ActionId ile yeni istek oluşturulmalıdır.

Her mantıksal aksiyon için yalnızca bir terminal sonuç commit edilebilir. Tamamlanma callback'i, ödül/etki veya event üretimi tekrar çalıştırılamaz. Aksiyon sonuçları için idempotency anahtarı ActionId ve sonuç türü gibi kararlı alanlardan türetilmelidir; rastgele veya pointer tabanlı anahtar kullanılmamalıdır.

## 6. Eşzamanlılık, çatışma ve kesilme politikası

ADR-0005, aksiyonların birlikte yürütülebilme/çatışma kurallarını açık uygulama ayrıntısı olarak bırakmıştır. Bu aşama bu boşluğu kapatmalıdır; ancak belirli oyun davranışlarını varsaymamalıdır.

Teknik tasarımda en az şu kararlar verilip belgelenmelidir:

1. Bir aktör aynı anda kaç aksiyon çalıştırabilir?
2. Aksiyonlar hangi kanal/kapasite/karşılıklı dışlama anahtarlarını talep edebilir?
3. Yeni aksiyon mevcut aksiyonu reddeder, kuyruğa alır veya açık bir kesme kuralıyla durdurur mu?
4. Aynı aktörün birbirini dışlayan iki aksiyonu aynı tick'te kabul edilirse kararlı öncelik nasıl belirlenir?
5. Kritik olay bir aksiyonu keserse aksiyon terminal `interrupted` olur mu, yoksa açıkça tanımlanmış askıya alma/yeniden başlatma davranışı mı uygulanır?
6. Dünya/aktör koşulları aksiyonun devamını imkânsız kılarsa hangi fazda ve hangi sonuçla durdurulur?

Önerilen genel ilke: varsayılan davranış belirsiz eşzamanlılığa izin vermemek; kapasite/kanal çatışmasını açıkça doğrulamak ve deterministik ret/iptal sonucu vermektir. Birden fazla paralel aksiyon ancak tanımları farklı kanalları açıkça talep ediyorsa desteklenmelidir. Nihai kanal modeli teknik tasarım ve testlerle karara bağlanır.

Kritik olayların zaman atlamasını kesme politikası değişmez. Aksiyon kesilme politikası ise olayın kritiklik kararından ayrı ve açık bir ActionInterruptionPolicy üzerinden tanımlanmalıdır. Her kritik olay her aksiyonu otomatik olarak iptal etmek zorunda değildir; fakat sonuç deterministik olmalı ve zaman atlaması kesildiğinde çalışan aksiyonun durumu belirsiz kalmamalıdır.

## 7. Aşama 6 TimeSkipController entegrasyonu

Aksiyonlar zaman atlamasını doğrudan gerçekleştirmez. Aksiyon veya üst seviye koordinatör bir hedef süre geçirilmesini talep ettiğinde mevcut `TimeSkipController` kullanılır.

- TimeSkipController'ın tek tick yürütme, segmentleme, olay işleme, critical interruption, cancellation ve commit davranışı korunur.
- Zaman atlaması sırasında ActionSystem aynı `actions_and_activities` fazında her tick için normal ilerleme mantığını yürütür.
- Bir aksiyonun hedef tick'i, zaman atlama segment sınırı olarak dikkate alınmalıdır; mevcut event scheduler'a uyumlu bir sınır mekanizması veya deterministik aksiyon bitiş olayı tasarlanmalıdır.
- Aksiyon bitişi, kesilmesi veya yeni bir aksiyonun başlaması başka bir aksiyonun/olayın durumunu etkileyebiliyorsa ilgili geçiş aynı pipeline kurallarıyla işlenmelidir.
- Kritik olayla kesilen zaman atlamasında son commit edilmiş tick'te ActionSystem durumu da commit edilmiş olmalıdır.
- İptal, daha önce commit edilmiş aksiyon ilerlemesini geri almaz; yalnızca güvenli commit sınırında durur.
- Aksiyonların normal yürütme ve zaman atlaması sonuçları aynı başlangıç durumu/girdilerde gözlemlenebilir biçimde eşdeğer olmalıdır.

Aşama 6'nın mevcut tick-by-tick güvenli yürütme yaklaşımı korunur. ActionSystem'in toplu ilerleme optimizasyonu bu aşamanın hedefi değildir.

## 8. Hata, transaction ve sahiplik güvenliği

- Aksiyon başlatma/ilerletme/sonuçlandırma işlemleri tick transaction modeline uymalıdır.
- Pipeline faz hatasında aksiyon durumu, kimlik/sequence üreticileri ve staged sonuçlar rollback edilebilmelidir.
- Commit hatasında Runtime fail-stop olur; ActionSystem aynı tick'i otomatik tekrar etmez.
- Dış yan etkiler (UI bildirimi, ses, platform işlemi, kalıcı dosya yazımı vb.) commit öncesi yayımlanamaz; bu tür adaptörler kapsam dışıdır.
- Handler/callback içinden ActionSystem'in dahili kapsayıcıları doğrudan değiştirilmemelidir; komutlar tanımlı güvenli komut sınırına alınmalıdır.
- ActionSystem ve WorldInstance ömürleri arasında dangling reference oluşmamalıdır.
- ActionSystem başka bir WorldInstance'ın WorldClock'una veya aksiyon durumuna erişememelidir.

## 9. Determinizm ve kimlik sıralaması

- Aksiyon komutları açık ve kararlı bir sıralama anahtarıyla işlenmelidir.
- Aynı tick'te gelen eşdeğer öncelikli komutlar kararlı sequence ile sıralanmalıdır.
- Çalışan aksiyonların ilerletme sırası pointer adresi, unordered container dolaşımı veya iş parçacığı zamanlamasına bağlı olamaz.
- ActionId/ActorId üretimi taşma denetimli olmalı; kimlik alanı sarılamaz veya yeniden kullanılmamalıdır.
- Aksiyon türü, payload şema sürümü ve gerekli devam durumu deterministik olarak karşılaştırılabilir olmalıdır.
- RNG gereken aksiyon davranışları mevcut deterministik RNG akışlarını kullanmalıdır; yeni global RNG oluşturulamaz.
- Aynı başlangıç durumu, komut dizisi, olay girdileri ve RNG durumu aynı ActionInstance durumlarını, terminal sonuçları, scheduler snapshot'ını ve doğrulanabilir state hash'ini üretmelidir.

## 10. Test ve doğrulama kapsamı

Catch2/CTest testleri en az şu başlıkları kapsamalıdır:

### Veri ve kimlik
- Geçerli/geçersiz ActionDefinition ve payload sürümü.
- ActionId/ActorId benzersizliği, taşma ve geçersiz kimlik.
- Farklı World Instance'larda aksiyon izolasyonu.
- Aynı WorldDefinition paylaşılırken ActionSystem durumlarının bağımsızlığı.

### Başlatma ve lifecycle
- Geçerli aksiyon başlatma ve geçersiz isteğin deterministik reddi.
- Accepted/queued → running → completed akışı.
- İptal, kesilme ve hata akışları.
- Terminal durumdan tekrar çalışma/ikinci sonuç üretiminin engellenmesi.
- Aynı ActionId için tamamlanma/sonuç callback'inin bir kez çalışması.
- Geçersiz/yaşam süresi bitmiş ActorId davranışı.

### Zaman sınırları
- 1 tick, birden çok tick ve büyük süreli sabit aksiyon.
- Hedef WorldTick'ten bir tick önce, hedef tick'te ve hedef tick sonrasında davranış.
- WorldTick maksimumu ve süre/target tick taşması.
- Değişken süreli faaliyet için doğru from/to aralığı.
- Pause sırasında aksiyonların ilerlememesi.
- Gerçek zaman/sistem saati/render FPS'sinin aksiyon sonucunu etkilememesi.

### Pipeline ve hata güvenliği
- Aksiyonların yalnızca actions_and_activities fazında ilerlemesi.
- Pipeline faz sırasının değişmemesi.
- Faz hatasında ActionSystem rollback.
- Commit hatasında fail-stop ve otomatik retry olmaması.
- Aynı tick'teki çoklu aksiyon komutlarının kararlı sırası.
- Callback sırasında yeni komut ekleme/iptal güvenliği.

### Çatışma ve olaylar
- Aynı aktörde çakışan aksiyonların tanımlı politikaya göre sonucu.
- Farklı kanallarda izin verilen paralel aksiyonlar (seçilirse).
- Kritik/normal olayların aksiyonlara etkisi.
- Aynı tick'te aksiyon tamamlanması ve olay tetiklenmesi sırası.
- Aksiyon kaynaklı olayların bir kez planlanması ve işlenmesi.

### Zaman atlama eşdeğerliği
- Normal tick yürütmesi ve TimeSkipController ile aynı hedefe ilerlemenin aynı aksiyon durumunu üretmesi.
- Zaman atlamasında aksiyon hedef tick'inin atlanmaması.
- Kritik olay nedeniyle kesilen atlamada aksiyonun son commit edilmiş ilerlemesi.
- İptal ve teknik hata sonrasında aksiyon/Runtime/scheduler durum tutarlılığı.
- Aksiyon bitiş olayının zaman atlama segmentlemesini doğru etkilemesi.

Testler gerçek `sleep`, sistem saati veya render FPS kullanmaz; kontrollü TickContext, fake clock, sahte actor/definition ve deterministik olay girdileri kullanır.

## 11. Dokümantasyon teslimleri

Aşama 7 uygulama çalışmasında şu belgeler teslim edilmelidir:

- `docs/architecture/stage-7-action-time-design.md`: sınıf/sorumluluk sınırları, veri sözleşmeleri, lifecycle diyagramı, tick sınırı semantiği, concurrency/channel politikası, interruption ve TimeSkip entegrasyonu.
- `docs/architecture/stage-7-action-time-acceptance.md`: gerçek uygulama dosyaları, commit'ler, test sayıları, CI run bağlantıları, kabul ölçütleri ve açık kalan maddeler.
- Bu planın güncellenmesi yalnızca uygulama kararı/plan sapması gerekiyorsa yapılmalıdır; plan sessizce geçmişe dönük değiştirilmemelidir.

ADR-0005 veya ADR-0006 değişikliği gerektiren kararlar ayrı ADR ile kaydedilmelidir.

## 12. Zorunlu CI ve teknik kabul kapıları

Aşağıdaki dört yapılandırmada CMake configure, build ve CTest başarılı olmalıdır:

1. Ubuntu Linux Debug
2. Ubuntu Linux Release
3. Windows MSYS2 UCRT64 Debug
4. Windows MSYS2 UCRT64 Release

Önceki aşamaların testleri korunur ve tümü yeniden çalıştırılır. Yeni ActionSystem testleri toplam test kapsamına eklenir. CI'da başarısız veya atlanan zorunlu bir kapı varsa aşama tamamlanmış sayılamaz.

Bağımsız denetim ayrı kaydedilir. Reviewer aracı/ayrı reviewer bulunamazsa bu durum açıkça belirtilir; aynı-oturum incelemesi bağımsız denetim diye sunulamaz.

## 13. Aşama 7 kabul ölçütleri

Aşama 7 ancak aşağıdakilerin tamamı sağlandığında teknik olarak kabul edilebilir:

1. Oyuncu ve NPC aynı ActionSystem API ve lifecycle sözleşmesini kullanır.
2. ActionSystem World Instance kapsamındadır ve başka instance'lardan izole çalışır.
3. Aksiyonlar kendi saatini oluşturmaz; yalnızca WorldClock tick'lerine göre ilerler.
4. WorldClock'u yalnızca SimulationRuntime ilerletir.
5. Sabit süreli aksiyon başlangıç/hedef tick semantiği kesin ve sınır testleriyle doğrulanmış olur.
6. Değişken süreli faaliyetler deterministik tick aralıkları üzerinden ilerleyebilir.
7. Başlatma, çalışma, tamamlanma, kesilme, iptal ve hata durumları birbirinden ayrıdır.
8. Terminal sonuçlar ve aksiyon etkileri aynı mantıksal aksiyon için yalnızca bir kez commit edilir.
9. Eşzamanlı aksiyon ve çatışma politikası açıkça belgelenmiş ve test edilmiş olur.
10. Kritik olay ve zaman atlaması kesilmesi sırasında aksiyon durumları tutarlı kalır.
11. Normal simülasyon ve zaman atlaması aynı aksiyon kurallarını yürütür ve eşdeğer sonuç üretir.
12. Pipeline faz sırası, scheduler lifecycle/rollback ve Runtime fail-stop davranışları bozulmaz.
13. Taşma, stale actor, geçersiz istek ve hata sınırları sessiz veri kaybı üretmez.
14. Önceki aşamaların bütün testleri ve yeni ActionSystem testleri başarılıdır.
15. Dört zorunlu CI yapılandırması başarılıdır.
16. Teknik tasarım ve kabul belgeleri tamamlanmıştır; bağımsız denetim durumu dürüstçe kaydedilmiştir.

## 14. Aşama sınırı ve sonraki adım

Aşama 7'nin tamamlanması, ActionSystem altyapısının kullanılabilir olduğunu gösterir; belirli oyun aksiyonlarının (uyku, dinlenme, üretim, toplama, inşa vb.) oyun davranışlarının tamamlandığı anlamına gelmez.

Aşama 8 — Kayıt/Yükleme Entegrasyonu, ancak Aşama 7'nin bütün kabul ölçütleri karşılanıp kullanıcı tarafından resmen kapatılmasından sonra başlayabilir. Aşama 8, WorldClock/takvim referansları yanında devam eden ActionInstance'ları, aksiyon kimlik/sequence üreticilerini, bekleyen olayları ve gerekli RNG devam durumunu sürümlü biçimde saklama/yükleme sorumluluğunu alacaktır.

Bu belge yalnızca Aşama 7'nin genel geliştirme planıdır. Kodlama başlatmaz, aşamayı uygulandı veya kabul edildi olarak işaretlemez ve Aşama 8'e geçiş yetkisi vermez.
