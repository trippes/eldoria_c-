# Dünya Zamanı Çekirdeği — Teknik Tasarım

- Durum: Aşama 4 uygulaması tamamlandı; dört platform/yapılandırma CI kapısı başarılı
- Son doğrulama: 2026-12-01
- İlgili kapanış kaydı: [Aşama 4 — Zamanlanmış Olay Sistemi](stage-4-scheduled-events-acceptance.md)
- İlgili karar: [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
- Hedef: C++20, Windows ve Linux
- Kapsam dışı: SDL3 entegrasyonu, dünya içeriği, NPC/ekonomi/üretim/savaş uygulamaları

## 1. Tasarım hedefi ve değişmezler

Zaman çekirdeği, Eldoria'daki bütün dünya simülasyonunun tek zaman otoritesi ve yürütme omurgasıdır. Bu katman oyun kurallarını tek başına tanımlamaz; kuralların ortak, sıralı, test edilebilir ve deterministik biçimde yürütülmesini sağlar.

Aşağıdaki değişmezler zorunludur:

1. Bir World Instance için tek bir `WorldClock` vardır.
2. `WorldClock` yalnızca `SimulationRuntime` tarafından, başarılı bir simülasyon adımının commit noktasında ilerletilir.
3. Normal simülasyon adımı sabit 60 Hz'dir. Bir tick 1/60 oyun saniyesidir.
4. Birikmiş tam tick'ler `carry` politikasıyla korunur; çalışma bütçesi dolduğunda borç silinmez.
5. Pause sırasında yeni gerçek süre dünya zamanına dönüştürülmez ve dünya simülasyonu ilerlemez.
6. Normal yürütme ve zaman atlaması aynı sistem kurallarını, olay sıralamasını ve durum geçişlerini kullanır.
7. Aynı başlangıç durumu, aynı sürüm, aynı girdiler ve aynı RNG durumuyla aynı deterministik yürütme sırası hedeflenir.
8. Core ve Simulation katmanları SDL3'e, pencere döngüsüne veya render FPS'sine bağımlı değildir.
9. Tick ve süre aritmetiğinde taşma sessizce sarılmaya (wraparound) bırakılamaz.
10. Bir olay veya aksiyon aynı mantıksal gerçekleşme için birden fazla kez tamamlanamaz.

## 2. Katmanlar ve sorumluluklar

| Bileşen | Sorumluluk | Yapmaması gereken |
|---|---|---|
| `MonotonicClock` | Gerçek geçen süre için monoton örnek sağlamak | Dünya tick'i üretmek veya takvim tarihi vermek |
| Platform clock adapter | Windows/Linux sayaçlarını `MonotonicClock` arayüzüne uyarlamak | Simülasyon kuralı yürütmek |
| `SimulationRuntime` | Süre biriktirmek, pause, carry ve tick yürütme koordinasyonu | NPC/ekonomi kurallarını kendi içinde barındırmak |
| `WorldClock` | Otoriter WorldTick değerini tutmak | Kendiliğinden ilerlemek veya takvim hesaplamak |
| `SimulationPipeline` | Tek tick'in fazlarını kararlı sırayla yürütmek | Gerçek zamanı ölçmek |
| `SimulationScheduler` | Zamanlanmış olayları saklamak ve kararlı sırayla sunmak | Olayların oyun etkisini kendi başına belirlemek |
| `WorldCalendar` | Tick'i World Definition takvimine çevirmek | Dünya saatini değiştirmek |
| `TimeSkipController` | Hedef tick'e güvenli ve verimli ilerlemeyi koordine etmek | WorldClock'u doğrudan hedefe atamak |
| `ActionSystem` | Oyuncu/NPC faaliyetlerinin ortak yaşam döngüsü | Kendi global saatini oluşturmak |
| Persistence adapter | Saat ve devam durumunu sürümlü biçimde serileştirmek | Yükleme sırasında olayları yeniden çalıştırmak |

Bağımlılık yönü tek yönlü olmalıdır: Platform → Runtime adaptasyonu; Runtime → saat ve pipeline sözleşmeleri; pipeline → soyut simülasyon sistemleri. WorldClock, Platform veya SDL3'ü tanımaz.

## 3. Tek tick yürütme sözleşmesi

### 3.1 Tick sınırı

Bir adım, `from_tick = T` ve `to_tick = T + 1` aralığını temsil eder. Sistemler aynı tick'in hangi anında çalıştıklarını belirsiz bırakmamalıdır. Önerilen anlam:

- Tick T, o ana kadar commit edilmiş dünya durumudur.
- `T → T+1` adımı, bir sonraki tick sınırına kadar gerçekleşen simülasyon değişikliklerini hesaplar.
- Tick T+1'e zamanlanmış olaylar, T+1 sınırında ve tanımlanmış olay fazında işlenir.
- Adımın tüm fazları başarılı olduktan sonra WorldClock T+1 olur.

Sistem API'leri `TickContext` alır. Bu bağlam en azından önceki tick'i, hedef tick'i, sabit adım oranını ve deterministik RNG erişimini taşır. Sistemler global saate yazma yetkisi almaz.

### 3.2 Zorunlu faz sırası

İlk uygulama için tek ve belgelenmiş yürütme sırası:

1. **Input/Command boundary:** Bu tick için kabul edilmiş oyuncu ve dış sistem komutlarını sabit sıra ile al.
2. **Due events:** Hedef tick'e ulaşan zamanlanmış olayları kararlı sırayla çıkar ve işle.
3. **World state transitions:** Olayların tetiklediği dünya düzeyi durum geçişlerini uygula.
4. **Actors and continuous simulation:** Oyuncu, NPC ve diğer sürekli simülasyon güncellemelerini çalıştır.
5. **Actions and activities:** Hareket dışındaki süreli faaliyetlerin ilerlemesini, tamamlanmasını veya kesilmesini değerlendir.
6. **Post-simulation events:** Bu adımda üretilen ve aynı tick'te çalışması açıkça izinli olayları deterministik kuralla işle; sonraki tick'e ait olayları kuyruğa al.
7. **Validation and commit:** Değişmezleri doğrula, tick işlemini commit et ve en son WorldClock'u hedef tick'e ilerlet.

Bu sıra başlangıç sözleşmesidir. Yeni faz eklemek veya faz sırasını değiştirmek mimari değişikliktir; ADR/test güncellemesi gerektirir. Bir faz içindeki sistemlerin sırası da kayıtlı bir sistem önceliği ve kararlı kimlikle belirlenmelidir; hash-map dolaşım sırasına veya iş parçacığı zamanlamasına bırakılamaz.

### 3.3 Hata ve atomiklik politikası

WorldClock'un erken ilerletilmesi yasaktır. Pipeline hata verdiğinde saat hedef tick'e geçmez ve pending tick tüketilmez.

Bununla birlikte yalnızca saati ilerletmemek, daha önce yan etkide bulunmuş sistemlerin değişikliklerini otomatik olarak geri almaz. Bu nedenle tick pipeline iki aşamalı uygulama ilkesini izlemelidir:

- **Prepare/evaluate:** Sistemler değişiklikleri geçici komut/değişiklik kümelerine yazar; henüz ortak dünya durumuna yayımlamaz.
- **Validate/commit:** Bütün fazlar başarılı ve değişmezler geçerliyse değişiklikler sabit sırayla uygulanır; ardından WorldClock ilerletilir.

Bir sistemin geçici değişiklik üretemediği veya geri alınamaz dış yan etki gerektirdiği durumlarda bu yan etki commit sonrasına ertelenir. Commit aşamasında telafi edilemeyen bir hata oluşursa runtime aynı tick'i otomatik tekrar etmemeli; oturumu güvenli hata durumuna almalı ve tanı bilgisi üretmelidir. Böylece kısmen uygulanmış tick'in ikinci kez çalıştırılması engellenir.

İlk aşamada bütün oyun sistemlerinin transaction altyapısını yazmak zorunlu değildir; ancak pipeline arayüzü bu ayrımı desteklemeli ve ilk gerçek sistem eklenmeden önce hata davranışı test edilmelidir.

## 4. SimulationRuntime sözleşmesi

`SimulationRuntime` iki ayrı işi birbirinden ayırır:

- **Accumulation:** Monoton saatten ölçülen gerçek süreyi tam tick ve kesirli tick birikimine dönüştürür.
- **Execution:** Pending tick'leri pipeline üzerinden birer birer yürütür.

Önerilen dış arayüz davranışı:

- `accumulate_from_monotonic_clock()`: ilk çağrıda referans örneği kurar; sonraki çağrılarda farkı biriktirir.
- `accumulate_elapsed(duration)`: test ve kontrollü sürme için süre enjekte eder.
- `advance_frame(step_budget)`: varsa gerçek süreyi biriktirir ve en fazla belirtilen sayıda tick yürütür; bütçe dolunca kalan tick'leri pending olarak tutar.
- `step_one_tick()`: bir pending tick için pipeline'i tam bir kez çalıştırır.
- `set_paused(bool)`: pause geçişinde sayaç taban çizgisini yeniler; pause aralığını biriktirmez.
- `pending_ticks()`: bekleyen tam tick borcunu salt okunur verir.

İsimler uygulama sırasında değişebilir; davranış sözleşmesi değişmemelidir. Bir frame içinde sıfır, bir veya birden fazla tick yürütülebilir. Render FPS'si hiçbir zaman tick miktarını doğrudan belirlemez.

`step_one_tick()` sırası:

1. Pause veya pending tick yoksa hiçbir durum değiştirmeden başarısız/boş sonuç döndürür.
2. `WorldTick::max()` sınırı kontrol edilir.
3. Pipeline için `T → T+1` bağlamı oluşturulur.
4. Pipeline değerlendirilir ve commit edilir.
5. Başarıdan sonra WorldClock T+1'e ilerletilir.
6. Başarıdan sonra pending tick bir azaltılır.
7. Hata durumunda saat ve pending tick tüketimi korunur; hata sınıfına göre retry-safe veya fail-stop sonucu bildirilir.

Runtime, birikmiş süreyi yürütme bütçesi nedeniyle asla atmaz. Birikmiş süre/pending tick sayacı taşarsa hata açıkça bildirilir; sayaç sarılmaz ve veri sessizce kaybolmaz.

## 5. Deterministik yürütme

Deterministik hedef için aşağıdaki sözleşmeler zorunludur:

- Sistem kayıt sırası açık bir öncelik ve kararlı sistem kimliği taşır.
- Aynı tick'teki olaylar `(scheduled_tick, priority, stable_sequence)` anahtarıyla sıralanır. Stable sequence monoton ve benzersizdir; pointer adresi veya hash değeri kullanılmaz.
- Aynı tick ve aynı öncelikte olay ekleme sırası deterministik olmalıdır.
- Olay kuyruğu, olay kimlikleri ve sequence üreticisinin devam değeri kaydedilir.
- RNG, tek bir global ve yarışa açık jeneratör yerine deterministik akışlara ayrılır. Akışın kimliği/seed'i ve gerekli devam durumu kaydedilir.
- Simülasyon sonucu üreten hesaplamalarda gerçek zaman, sistem saati, render delta'sı veya platforma özgü rastgelelik kullanılmaz.
- Çok iş parçacıklı sistemler sonuçları sabit bir birleştirme sırasıyla commit etmedikçe deterministik kabul edilmez. İlk çekirdek sürümünde simülasyon yürütmesi tek iş parçacıklı tutulur.
- Kayan nokta işlemlerinin farklı platformlarda bit düzeyinde aynı sonucu vermesi garanti edilmez. Kritik kararlar için tamsayı/sabit nokta veya toleranslı doğrulama stratejisi seçilir; platformlar arası deterministik gereksinim ayrıca test edilir.

Deterministik doğrulama, aynı başlangıç durumu ve girdilerle üretilen durum özeti/hash dizisinin tekrar çalıştırmalarda aynı olmasını kapsamalıdır. Hash yalnızca tanılama/test aracıdır; kalıcı kimlik yerine kullanılmaz.

## 6. Zamanlanmış olay sistemi

Zamanlanmış olay en az şu alanlara sahip olmalıdır:

- benzersiz `EventId`,
- `scheduled_tick`,
- `priority`,
- kararlı `sequence`,
- olay türü ve sürümlü payload,
- gerekiyorsa kaynak/ilişki kimliği.

Scheduler aşağıdaki işlemleri sağlamalıdır: olay ekleme, kimlikle iptal etme, bir sonraki olay zamanını sorgulama, belirli tick'e kadar gelen olayları kararlı sırayla alma ve kayıt/yükleme.

Kurallar:

- Geçmiş tick'e olay ekleme politikası açık olmalıdır; varsayılan olarak reddedilir veya tanımlı bir sonraki tick'e normalize edilir, sessizce geçmişte bırakılmaz.
- Aynı EventId ikinci kez eklenemez.
- Olay işleme, olayın işlenmiş/commit edilmiş durumunu tekilleştirme garantisiyle günceller.
- Olay işlenirken üretilen yeni olaylar için aynı tick'te çalışmasına izin verilip verilmediği faz sözleşmesiyle belirlenir; sınırsız aynı-tick olay döngüsüne karşı sınır/tespit bulunur.
- Olay callback'leri scheduler'ın iç kapsayıcısını doğrudan değiştiremez; ekleme/iptal komutları güvenli bir komut kuyruğuna alınır.

## 7. Olay tabanlı zaman atlaması

Zaman atlaması bir WorldClock ataması değildir; Runtime'ın kontrollü yürütme kipidir. Normal ve atlama yürütmesi aynı olayları ve dünya kurallarını kullanır.

### 7.1 Segmentleme

TimeSkipController hedef tick `target_tick` belirler. Her iterasyonda bir sonraki sınır şunların en küçüğüdür:

- hedef tick,
- scheduler'daki bir sonraki olay tick'i,
- kritik kesilme değerlendirmesi gerektiren bir sonraki sınır,
- herhangi bir sistemin toplu ilerletme için bildirdiği zorunlu ara sınır.

Böylece dünya, olayların olmadığı uzun aralıkları toplu işleyebilir; olay sınırında durur, ilgili olayları normal tick sözleşmesiyle işler ve devam kararını verir.

### 7.2 Toplu ilerletme sözleşmesi

Bir sistem aralık `[from_tick, to_tick]` için toplu ilerleme uygulayacaksa:

- bu aralıkta gözlemlenebilir ara olay/karar gerektirmediğini beyan etmelidir;
- aralık sonu durumunu normal tick yürütmesinin üreteceği durumla eşdeğer üretmelidir;
- ilk/son tick sınırı semantiğini açıkça tanımlamalıdır;
- kritik olay oluşturabilecek koşullar için bir sonraki kontrol sınırını bildirmelidir;
- deterministik olmalı ve aynı girdide aynı sonucu vermelidir.

Bu koşulları karşılamayan sistemler toplu ilerleme yapamaz; daha küçük adımlarla yürütülür. Toplu ilerleme, sistemin kendi alternatif oyun kuralını uygulamasına izin vermez.

### 7.3 Kritik kesilme

Kesilme politikası `critical`'dır. Kritik olay önce kendi olay fazında işlenir; ardından zaman atlaması durdurulur ve sonuç kullanıcıya/üst katmana bildirilir. Kritik olmayan olaylar işlenir ve atlama sürer. Kritik sınıflandırma, olay türü ve oyuncuyla ilişki üzerinden açık politika ile yapılır; tüm olayları kesme olarak sınıflandırmak yasaktır.

Sonuç en azından tamamlandı, kritik olay nedeniyle kesildi, iptal edildi ve hata durumlarını ayırt etmelidir. Kesilme anında WorldClock, işlenmiş son commit edilmiş tick'te kalır; hedef tick'e sıçramaz.

## 8. Takvim ve aksiyon sınırları

`WorldClock` yalnızca monoton tick tutar. `WorldCalendar` World Definition kimliği/sürümüyle tick'i tarih, gün, ay, yıl ve mevsime dönüştürür. Takvim değişikliği geçmiş tick değerlerini değiştirmez; takvim epoch ve sürümü açıkça saklanır.

`ActionSystem` oyuncu ve NPC için aynı yaşam döngüsünü uygular. Sabit süreli aksiyon başlangıç ve hedef tick taşır. Değişken süreli faaliyet geçen tick aralığını ve girdileri işler. Aksiyonlar WorldClock'u ilerletemez. Tamamlanma/iptal olayları tekilleştirilir ve aynı tick faz sırasına uyar.

## 9. Kayıt/yükleme sözleşmesi

Save Game, zaman çekirdeğinin devamlılığı için en az şunları saklar:

- World Definition ve World Instance kimlik/sürümleri,
- WorldTick,
- WorldCalendar kimliği, sürümü ve epoch referansı,
- bekleyen olay payload'ları, EventId, scheduled tick, priority, stable sequence ve sequence üreticisi,
- devam eden aksiyonların durumları, başlangıç/hedef tick'leri ve gerekli ilerleme verileri,
- deterministik RNG akışlarının kimlikleri ve devam durumları,
- toplu ilerleme/uzun faaliyetlerin devam için gerekli sistem durumları,
- kayıt şeması ve simülasyon sürümü.

Gerçek zaman biriktiricisinin monotonic örneği oturumlar arasında taşınmaz. Uygulama yeniden açıldığında eski sayaç örneği kullanılmaz; yeni baseline kurulur. Pending gerçek zaman tick borcunun kayıt altına alınıp alınmayacağı ayrıca tanımlanmalıdır; ilk sürümde güvenli varsayılan, yalnızca commit edilmiş dünya durumunu kaydetmek ve kapanışta işlenmemiş gerçek zaman borcunu offline ilerlemeye çevirmemektir.

Yükleme doğrulama yapmadan olayları çalıştırmaz. Şema/sürüm uyumsuzluğu açık hata veya tanımlı migration gerektirir. Olay kimlikleri ve aksiyon durumları sayesinde aynı olayın/ödülün ikinci kez uygulanması engellenir.

## 10. Taşma ve sınır güvenliği

- `WorldTick` unsigned 64-bit kalır.
- `current_tick + delta`, `seconds * ticks_per_second`, hedef tick ve pending tick toplamları işlemden önce sınanır.
- `WorldTick::max()` değerinde yeni tick yürütülemez; saat sarılmaz.
- Monoton sayaç farkı negatif/geri hareketli görünürse hata üretilir.
- Sayaç farkının nanosecond temsiline sığmaması açık hata üretir.
- Kesirli tick dönüşümünde kalıntı korunur ve ara çarpımlar taşma güvenli yapılır.
- Hata, birikmiş süreyi veya saat durumunu kısmen değiştirmemelidir; aritmetik önce doğrulanır, sonra state commit edilir.

## 11. Aşamalı uygulama planı ve çıkış kapıları

### Aşama 1 — Tick pipeline ve Runtime yürütme sözleşmesi
- Pipeline arayüzü, TickContext ve sabit faz sırası.
- WorldClock'un yalnızca başarılı commit sonrası ilerlemesi.
- Pending tick'in yalnızca başarılı yürütme sonrası azalması.
- Hata/fail-stop davranışı ve sahte pipeline testleri.

**Çıkış kapısı:** Pipeline başarısız olduğunda WorldClock ve pending tick değişmiyor; başarılı adımda ikisi tam bir tick ilerliyor.

### Aşama 2 — Taşma ve zaman güvenliği
- WorldTick aritmetik yardımcıları ve sınır testleri.
- Kesirli süre biriktiricisi, monoton saat geriye gitme ve pause geçişleri.
- Aritmetik hata durumunda state'in değişmediği testler.

**Çıkış kapısı:** Sınır koşulları taşma/sarma veya sessiz veri kaybı üretmiyor.

### Aşama 3 — Deterministik yürütme
- Sabit sistem kayıt/sırası.
- Sabit olay sıralaması ve sequence.
- Deterministik RNG akışları ve tekrar oynatma testleri.
- Durum özeti/hash tabanlı karşılaştırma.

**Çıkış kapısı:** Aynı girdili tekrar çalıştırmalar aynı olay/sistem sırası ve aynı doğrulanabilir simülasyon durumunu üretiyor.

### Aşama 4 — Zamanlanmış olay sistemi
- EventId, priority, sequence, schedule/cancel/due API.
- Aynı tick olay sırası, tekilleştirme ve aynı-tick ekleme kuralları.
- Scheduler kayıt/yükleme serileştirme sözleşmesi.

**Çıkış kapısı:** Aynı tick olayları deterministik ve bir kez işleniyor; iptal ve kayıt/yükleme doğru çalışıyor.

### Aşama 5 — Dünya takvimi
- World Definition tabanlı takvim modeli ve sürüm.
- Tick dönüşümü, epoch ve sınır testleri.
- Bağımsız World Instance doğrulaması.

**Çıkış kapısı:** Birden fazla takvim aynı tick çekirdeğiyle doğru ve bağımsız çalışıyor.

### Aşama 6 — Olay tabanlı zaman atlaması
- Hedef tick ve segmentleme.
- Toplu ilerleme sistem sözleşmesi.
- Kritik/önemsiz olay ayrımı ve kesilme sonucu.
- Normal yürütmeyle eşdeğerlik testleri.

**Çıkış kapısı:** Kritik olay atlanmıyor; kritik olmayan olay işlenip atlama sürüyor; normal ve atlama yürütmesi aynı kuralları koruyor.

### Aşama 7 — Aksiyon zaman altyapısı
- Ortak oyuncu/NPC ActionSystem sözleşmesi.
- Sabit/değişken süreli faaliyetler.
- Tamamlanma, kesilme ve iptal tekilleştirmesi.

**Çıkış kapısı:** Aksiyonlar ortak WorldClock'a göre ilerliyor ve yalnızca bir kez sonuçlanıyor.

### Aşama 8 — Kayıt/yükleme entegrasyonu
- Sürümlü zaman çekirdeği serileştirmesi.
- Olay, aksiyon ve RNG devam durumları.
- Yükleme sonrası tekrar işleme/idempotency testleri.

**Çıkış kapısı:** Kaydet-yükle-devam senaryosu, aynı girdiler altında kesintisiz yürütmeyle eşdeğer sonuç veriyor.

Her aşama Ubuntu ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarında derlenip test edilmeden tamamlandı sayılmaz. Zaman birim testleri gerçek sleep'e dayanmaz; sahte saat ve kontrollü tick yürütmesi kullanır.

## 12. İlk uygulama kapsamı

İlk kod aşamasında yalnızca şu kapsam hedeflenir:

- `SimulationPipeline` / tick yürütme sözleşmesi,
- `SimulationRuntime` entegrasyonu,
- `WorldClock` commit sınırı,
- sahte pipeline ve sahte saat testleri,
- hata, pause, carry ve taşma davranışları.

Zamanlanmış olaylar, takvim, zaman atlaması, aksiyonlar ve persistence bu aşamada uygulama kapsamına alınmaz; ancak arayüz sınırları bu tasarımla çelişmeyecek şekilde korunur. Dünya, NPC, ekonomi, üretim, savaş veya ekoloji kodlamasına bu temel kabul kapısı geçilmeden başlanmaz.


## 13. Aşama 2 — aritmetik güvenliği ve zamansal bütünlük

WorldTick hâlâ std::uint64_t tür takma adı olarak kalır. try_add, try_subtract ve try_multiply yardımcıları yalnızca işlem sonucu temsil aralığına sığıyorsa çıktı parametresini günceller; başarısız işlem çıktı değerini değiştirmez. Runtime, saniye-tick çarpımında, tam tick toplamında, pending tick birikiminde ve hedef tick üretiminde bu kontrolleri kullanır.

Gerçek süre dönüşümü kayan nokta kullanmaz. Nanosaniyeler önce tam saniye ve saniye altı kalan olarak ayrılır; yalnızca 1 milyardan küçük kalan değer 60 ile çarpılır. Bu ara çarpımın üst sınırı 60 milyardır ve uint64 aralığındadır. Kesirli pay, 1 saniyenin nanosaniye paydasıyla saklanır ve her başarılı birikimde korunur. Runtime'ın pending ve fractional durumları, bütün aritmetik kontrolleri tamamlandıktan sonra birlikte güncellenir.

Monoton örnekleme, geriye giden sayaç değerini ve farkın std::chrono::nanoseconds::rep aralığına sığmamasını reddeder. Süre biriktirme başarısız olursa son başarılı örnek baseline olarak kalır; sonraki geçerli örneklemeyle devam edilebilir. Pause geçişi çalışan aralığı kapatır, resume yeni baseline kurar; pending tick ve fractional remainder korunur.

Bu aşamadaki taşma testleri gerçek zaman beklemesi kullanmaz. Pending tick'in en üst sınıra yakın durumunu üretmek için üretim API'sine test setter eklenmemiştir; pending toplama sınırı, Runtime'ın kullandığı aynı try_add fonksiyonunun sınır testleriyle doğrulanır.


## 12. Aşama 3 — Deterministik yürütme sözleşmesi

Aşama 3, bu belgedeki yedi tick fazını ve Runtime/WorldClock commit sınırını değiştirmez. Yeni deterministik altyapı, var olan SimulationPipeline üzerine eklenir; oyun sistemleri henüz tanımlı değilse kayıt listesi boş kalabilir.

### 12.1 Sistem kayıt ve yürütme sırası

Her kayıt şu metadata'yı taşır: kararlı id, mevcut yedi fazdan biri ve işaretli 32-bit priority. Sistemler şu anahtarla artan sırada yürütülür:

(phase_ordinal, priority, stable_id)

- Faz sırası TickPhase mimari sırasıdır ve değiştirilemez.
- Aynı fazda düşük sayısal priority önce çalışır.
- Priority eşitse ASCII sistem kimliği artan leksikografik sırada kullanılır.
- Sistem kimlikleri boş olamaz; yalnızca ASCII harf, rakam, nokta, alt çizgi ve tire kabul edilir. Böylece sıralama locale/Unicode normalizasyonuna bağlı değildir.
- Kimlikler bütün pipeline genelinde benzersizdir; aynı kimliğin başka fazda tekrar kaydı da hatadır.
- Kayıt anında liste deterministik anahtara göre sıralanır. Kayıt sırası, callback/pointer adresi ve sırasız kapsayıcı dolaşımı sıralamaya katılmaz.
- Tick çalışırken kayıt değiştirmek ve pipeline'ı yeniden girişli çalıştırmak reddedilir.
- Callback'lerin yakaladığı nesnelerin ömrü pipeline'dan uzun olmalıdır. İlk sürüm tek iş parçacıklıdır; callback'lerin deterministik yan etki üretmesi sistem sahibinin sorumluluğudur.

Sistemlerin boş olduğu ilk çekirdek yapılandırması geçerlidir. Bu aşamada NPC, ekonomi, üretim veya savaş sistemi kaydedilmez.

### 12.2 Olay sıralama değeri ve sequence

Aşama 4 scheduler'ına temel olacak, olay kuyruğu oluşturmayan değer sözleşmesi:

EventOrderKey = (scheduled_tick: uint64, priority: int32, stable_sequence: uint64)

Karşılaştırma alan alan artan sıradadır. StableSequenceGenerator, başlangıç değeri açıkça verilen monoton uint64 sayaçtır; en büyük değer bir kez üretilebilir ve sonraki istekte açık tükenme sonucu verir. Sessiz sarma yoktur.

Bir koleksiyon sıralanmadan önce aynı tam anahtara sahip iki kayıt reddedilir. Böylece farklı payload'ların eşit anahtarla belirsiz sıraya düşmesi engellenir. Sequence üretiminin çağrı sırası da deterministik sistem/faz yürütmesinden gelmelidir. Bu değer sözleşmesi EventId, schedule/cancel, kalıcı kuyruk veya scheduler davranışı sağlamaz.

### 12.3 Deterministik RNG

Rastgele sayı üretimi algoritması PCG-XSH-RR 64/32 (PCG32), uygulama sürümü pcg32-xsh-rr-v1 olarak sabitlenmiştir.

- Durum: iki uint64_t değeri (state, increment); increment tek olmak zorundadır.
- Durum geçişi: state = old_state * 6364136223846793005 + increment (unsigned 64-bit modulo aritmetik).
- Çıktı: önceki state üzerinde XSH-RR 64→32 bit permütasyonu; rotasyon std::rotr ile uygulanır.
- Seed başlatma, PCG C referans akışındaki iki adımlı prosedürü kullanır: state=0; increment=(stream_id<<1)|1; bir çıktı adımı; state += seed; ikinci çıktı adımı. Başlatma adımlarının çıktıları kullanıcıya verilmez.
- Stream kimliği 0..2^63-1 aralığındadır; daha büyük değer reddedilir. Her akışın increment değeri kendi kimliğinden türetilir.
- bounded(n) sıfırdan büyük üst sınır ister ve modulo bias'ı önlemek için rejection sampling kullanır. std::uniform_int_distribution kullanılmaz.
- Durum dışarı alınabilir ve yalnızca tek increment doğrulamasından sonra geri yüklenebilir. Tam kayıt/yükleme entegrasyonu Aşama 8'e aittir.
- RNG güvenlik/kriptografik amaçlı değildir. Simülasyonun tek iş parçacıklı yürütmesinde her sistem kendi tanımlı akışını kullanmalıdır; ortak bir global RNG oluşturulmaz.

Aynı seed, stream kimliği ve çağrı dizisi aynı uint32 dizisini üretir. Referans test vektörü seed=42, stream_id=54 için A15C02B7, 7B47F409, BA1D3330, 83D2F293, BFA4784B, CBED606E çıktılarıdır. Algoritma ve seeding davranışı bu vektörle sabitlenmiştir.

### 12.4 Durum özeti

DeterministicStateHasher, FNV-1a 64-bit (offset basis 14695981039346656037, prime 1099511628211), kanonik little-endian alan kodlaması, sürüm fnv1a64-le-v1 kullanır. Tip etiketleri sırasıyla u8=0x01, u32=0x02, u64=0x03, i32=0x04 ve string=0x05'tir. Her alan; alan adı uzunluğu, alan adı baytları, tip etiketi ve değer baytları olarak sırayla beslenir. Tamsayılar little-endian olarak byte byte yazılır; signed 32-bit değerlerin uint32 dönüşümü C++20 modulo dönüşüm kurallarını izler. String uzunluğu ve bayt içeriği açıkça eklenir.

Hasher hiçbir C++ nesnesinin bellek temsilini okumaz; padding, pointer, native endianness ve container iterasyon sırası otomatik olarak dahil edilmez. Sırasız koleksiyon kullanan çağıran kod, alanları kararlı bir anahtara göre sıralayıp eklemelidir. Floating-point overload'u bilerek sunulmaz.

Bu çekirdekte ortak bir WorldState modeli henüz bulunmadığından özet, çağıranın açıkça eklediği alanları kapsar. Aşama 3 doğrulama senaryosu WorldTick, deterministik test sistemlerinin durum değeri, RNG çıktıları ve olay sıralama anahtarlarını ekler. Henüz mevcut olmayan oyun dünyası, NPC, ekonomi, üretim, savaş, dış kaynak veya SDL verileri kapsanmaz. Bu mekanizma tam Save/Load veya otomatik tüm-dünya snapshot'ı değildir. FNV-1a çakışmaya dayanıklı kriptografik hash değildir; tanılama ve tekrar oynatma karşılaştırması içindir.

### 12.5 Tekrar oynatma kabul testi

İki bağımsız runtime aynı başlangıç tick'i, sabit 60 Hz adımlama, aynı sistem tanımları, seed/stream, kontrollü olay anahtarları ve aynı süre girdisiyle çalıştırılır. Kayıt sırası ve olay giriş sırası testte ters çevrilir. Sistem izi, sıralanmış olay anahtarları, RNG çıktıları, her tick'in ilerleme izi, son tick ve durum özeti birebir karşılaştırılır.

Platformlar arası aynı algoritma davranışı Ubuntu ve Windows MSYS2 UCRT64 Debug/Release CI matrisinde aynı test vektörleriyle doğrulanır. Gerçek sleep, sistem saati, SDL veya render döngüsü kullanılmaz.

## 10. Aşama 4 — zamanlanmış olay altyapısı

Aşama 4, mevcut EventOrderKey ve StableSequenceGenerator bileşenlerini kullanarak SimulationScheduler ve EventHandlerRegistry ekler. EventId monoton kimlik alanıdır; stable_sequence ise aynı tick ve öncelikte deterministik sıralama içindir. İki değer birbirinin yerine kullanılmaz.

EventRecord şu verileri taşır: kimlik, (scheduled_tick, priority, stable_sequence) sıralama anahtarı, kararlı ASCII olay türü ve schema_version alanı taşıyan opak payload. Bu aşama payload serileştirmesi veya kayıt/yükleme uygulamaz.

Scheduler yaşam döngüsü Pending → Claimed → Completed şeklindedir. Yalnızca Pending olay iptal edilebilir; yalnızca Claimed olay tamamlanabilir veya tekrar Pending durumuna döndürülebilir. Bir tick için scheduler'ın değer kopyası alınabilir; faz hatasında bu checkpoint geri yüklenerek hem olay durumu hem de ID/sequence üreticileri eski haline getirilir. Commit hatası sonrasında mevcut SimulationRuntime fail-stop sözleşmesi değişmez.

Faz politikası:
- Tick başlangıcında hedef tick ve Input/Command boundary açılır.
- Due-events fazında hedef tick'e kadar bekleyen olaylar sıralanarak Claim edilir.
- Due-events fazında veya bu faz tamamlandıktan sonra Post-simulation events başlamadan önce aynı tick'e eklenen olaylar Post-simulation events fazına ertelenir; Due-events kuyruğuna ikinci kez dahil edilmez.
- Post-simulation events başladıktan sonra aynı tick'e yeni olay eklemek reddedilir.
- Gelecek tick'e olay eklemek kabul edilir; geçmiş tick'e olay eklemek reddedilir.
- Tick commit edilebilmek için hedef tick'e kadar vadesi gelmiş bütün olaylar Completed olmalıdır.

Handler kayıtları olay türü kimliği üzerinden std::map ile tutulur. Yinelenen tür kaydı reddedilir. Handler'lar TickContext ve salt okunur EventRecord alır; çağrı sırası scheduler tarafından üretilen sıralı olay listesiyle belirlenir. Handler'a WorldClock veya scheduler iç kapsayıcısına doğrudan erişim verilmez.

Bu modül tek iş parçacıklı yürütme içindir. Dış dünya yan etkileri handler içinde yapılmamalı; dünya değişiklikleri pipeline'ın prepare/commit sınırına taşınmalıdır. Olay handler'larının tüm dünya değişiklikleri için atomik transaction sağlayan genel bir world-state deposu bu aşamada mevcut değildir; pipeline entegrasyonunda scheduler checkpoint'i ile dünya değişiklik checkpoint'i aynı tick transaction'ına bağlanmalıdır.


### 10.1 Pipeline transaction adapter

`ScheduledEventPipeline` binds the scheduler to the existing seven-phase pipeline. It opens a scheduler checkpoint at the input boundary, dispatches due and post-simulation events in their designated phases, and marks claimed events Completed only after the configured world commit callback succeeds.

A phase/system failure invokes the new `SimulationPipeline::rollback_tick` hook. The scheduled-event adapter restores the scheduler using a no-throw state swap, preserving event IDs, sequence generation, pending records, and lifecycle states for a retry. Commit failure intentionally does not invoke rollback: the runtime remains fail-stop, claimed records remain in the failed scheduler state, and the adapter exposes its pre-tick scheduler checkpoint for explicit recovery/reconciliation. This avoids silently replaying a possibly partially committed world mutation.

The adapter's commit callback is the integration point for a world-state transaction. It must itself guarantee atomic publication or report a commit failure. The scheduler checkpoint does not by itself roll back arbitrary side effects performed by user callbacks; event handlers and systems must stage world mutations until this callback.


### 10.2 Pending event snapshot and deterministic state comparison

SimulationScheduler::pending_events() returns a value snapshot of all Pending records in canonical (scheduled_tick, priority, stable_sequence) order. Callers cannot mutate scheduler-owned records through this snapshot. Replay/state-hash tests include pending event identity, ordering fields, event type, payload schema version, and payload bytes so future scheduled work is part of the compared state.


## Aşama 5 uygulama notu — WorldCalendar

Takvim şablonu `content/calendars/eldoria.standard.v1.calendar` sürümlü veri varlığında tutulur; ay ve gün adları C++ kaynak kodunda ikinci bir sözlük olarak tanımlanmaz. `load_world_calendar_definition(std::istream&)` bu veriyi katı biçimde ayrıştırır ve kimlik/sürüm, 12 ay, tek ortak ve sıralı 30 gün adı döngüsü, dört sabit mevsim aralığı ve 60/60/60/24 zaman oranlarını doğrular.

`WorldDefinition` takvim şablonunu sahiplenir. `WorldInstance` paylaşılan değişmez WorldDefinition'a, kendi WorldClock'una ve kendi WorldCalendarEpoch'una sahiptir; kopyalanamaz/taşınamaz ve kendi salt okunur WorldCalendar projeksiyonunu saklar. Yeni instance epoch'u WorldTick 0 ile başlar. Böylece aynı WorldDefinition'dan üretilen instance'lar farklı prosedürel başlangıç tarihleri kullanabilir. Bu modeller yalnızca zaman/takvim sahipliği için minimaldir; genel dünya içeriği veya persistence modeli değildir.

`WorldCalendar` doğrulanmış takvim tanımının değer kopyasını ve epoch'u kullanarak mevcut tick'i salt okunur biçimde tarihe dönüştürür. Dünya zamanını ilerletmez; WorldClock'u değiştirmez. Prosedürel epoch üretimi seed, kararlı instance anahtarı ve yıl aralığına bağlıdır. Ayrıntılar [Aşama 5 uygulama ve kabul kaydında](stage-5-world-calendar-acceptance.md) açıklanır.
