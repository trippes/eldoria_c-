# Eldoria — Dünya Zamanı Çekirdeği: Birleşik Mimari ve Tamamlanma Dosyası

- Belge türü: **Tek kanonik başvuru belgesi**
- Depo: `trippes/eldoria_c-`
- Dal: `feature/world-time-core`
- Birleştirme tarihi: 2026-12-02
- Kapsam: Dünya zamanı çekirdeğinin ortak mimarisi ve Aşama 1–8'e ait plan, tasarım, teknik inceleme ve kabul kayıtları
- Durum: **Aşama 1–8 tamamlandı; zaman çekirdeği mevcut kapsamıyla kapalıdır. Yeni bir zaman çekirdeği aşaması tanımlanmamıştır.**

## 1. Bu belgenin otoritesi


> **Adlandırma notu:** Bu belgedeki Aşama 1–8 numaraları yalnızca **Zaman Çekirdeği Tarihsel Aşamaları (ZÇ-01–ZÇ-08)** anlamına gelir. Bunlar `development-roadmap.md` içindeki **Genel Yol Haritası (GY)** aşamaları değildir. Örneğin ZÇ-05 Dünya Takvimi, GY-05 Kıtalar ve Büyük Ölçekli Coğrafya'dan tamamen farklı bir çalışmadır. Aşağıdaki özgün kaynak başlıkları tarihsel kayıt bütünlüğü için korunmuştur.

Bu dosya, Eldoria C++ dünya zamanı çekirdeği için tek kanonik mimari başvuru noktasıdır. Zaman çekirdeğiyle ilgili yeni geliştirme, hata düzeltmesi, entegrasyon veya inceleme çalışmalarında öncelikle bu belge kullanılmalıdır.

Aşağıdaki bölümlerde eski belgelerin içerikleri tarihsel kayıtları ve teknik ayrıntıları korunarak bir araya getirilmiştir. İçeriklerin özgün aşama başlıkları, commit kimlikleri, test sonuçları, kapsam sınırları ve o tarihteki kabul durumları değiştirilmemiştir. Birleştirme işlemi, eski belgelerde yazan tarihsel durumları geriye dönük olarak değiştirmez.

### 1.1. Aşama durumu

| Tarihsel kimlik | Konu | Birleşik dosyadaki kayıt |
|---:|---|---|
| ZÇ-01–ZÇ-03 | Runtime, tick yürütme, deterministik temel ve ortak çekirdek sözleşmeleri | Bölüm 2'deki genel teknik tasarım |
| ZÇ-04 | Deterministik zamanlanmış olay sistemi | Bölüm 3 |
| ZÇ-05 | Dünya takvimi | Bölüm 4 |
| ZÇ-06 | Olay tabanlı zaman atlaması | Bölüm 5 |
| ZÇ-07 | Aksiyon zaman altyapısı | Bölüm 6 |
| ZÇ-08 | Save/Load entegrasyonu | Bölüm 7 |

### 1.2. Gelecekteki çalışma kuralları

1. `WorldClock` her World Instance için tek zaman otoritesidir.
2. Yeni oyun sistemleri kendi global saatlerini veya bağımsız tick mekanizmalarını oluşturmaz.
3. Simülasyon sistemleri mevcut Runtime, Pipeline, Scheduler, Calendar, ActionSystem ve Persistence sözleşmelerini kullanır.
4. Bu dosyadaki tarihsel plan ve kabul kayıtları uygulama geçmişinin kanıtıdır; güncel mimari değişiklikler bu dosyanın kanonik tasarım bölümüne ve gerekiyorsa ADR kayıtlarına işlenmelidir.
5. Zaman çekirdeği mevcut kapsamıyla tamamlanmıştır. Yeni bir aşama ancak ayrı bir gerekçe ve açık kullanıcı kararıyla tanımlanabilir. Bu birleştirme işlemi yeni bir aşama başlatmaz.
6. ADR-0005 ve ADR-0006 karar kayıtları ayrı ve bağlayıcı mimari kararlar olarak kalır; bu dosya onları geçersiz kılmaz.

### 1.3. Ayrı tutulan bağlayıcı kararlar

- [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
- [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)

---


---

# 1. Kaynak belge: `docs/architecture/world-time-core-design.md`

# Dünya Zamanı Çekirdeği — Teknik Tasarım

- Durum: Aşama 4 uygulaması tamamlandı; dört platform/yapılandırma CI kapısı başarılı
- Son doğrulama: 2026-12-01
- İlgili kapanış kaydı: [Aşama 4 — Zamanlanmış Olay Sistemi](world-time-core-complete.md#2-kaynak-belge-docsarchitecturestage-4-scheduled-events-acceptancemd)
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

`WorldCalendar` doğrulanmış takvim tanımının değer kopyasını ve epoch'u kullanarak mevcut tick'i salt okunur biçimde tarihe dönüştürür. Dünya zamanını ilerletmez; WorldClock'u değiştirmez. Prosedürel epoch üretimi seed, kararlı instance anahtarı ve yıl aralığına bağlıdır. Ayrıntılar [Aşama 5 uygulama ve kabul kaydında](world-time-core-complete.md#4-kaynak-belge-docsarchitecturestage-5-world-calendar-acceptancemd) açıklanır.

---

# 2. Kaynak belge: `docs/architecture/stage-4-scheduled-events-acceptance.md`

# Aşama 4 Kapanış Kaydı — Deterministik Zamanlanmış Olay Sistemi

- Durum: **Tamamlandı**
- Tarih: 2026-12-01
- Depo: trippes/eldoria_c-
- Dal: feature/world-time-core
- Doğrulanan uygulama commit'i: 8c67d973457a69b29479bc32ec9c95cbf586ddf2
- GitHub Actions run: [46621993856](https://github.com/trippes/eldoria_c-/actions/runs/46621993856)

## 1. Teslim edilen altyapı

- Mevcut EventOrderKey ve StableSequenceGenerator sözleşmeleri üzerine SimulationScheduler eklendi.
- EventId ile stable_sequence birbirinden bağımsız tutuldu; iki sayaçta da uint64 taşması açık hata üretir.
- EventRecord, kararlı ASCII event_type ve sıfır olmayan schema_version taşıyan opak EventPayload eklendi.
- Scheduler; schedule, cancel, contains, next_scheduled_tick, pending_events, take_due_events, complete ve fail davranışlarını sağlar.
- Olay yaşam döngüsü Pending → Claimed → Completed olarak uygulanır. Yalnızca Pending olay iptal edilir; yalnızca Claimed olay tamamlanır veya tekrar Pending'e bırakılır.
- Handler registry kararlı olay türü kimliğiyle kayıt yapar, duplicate kayıtları reddeder ve scheduler'ın sıralı olay listesini değiştirmeden işler.
- ScheduledEventPipeline, olay sistemini mevcut yedi fazlı pipeline'a bağlar; ikinci bir tick döngüsü oluşturmaz.
- Faz hatasında scheduler checkpoint'i no-throw swap ile geri yüklenir. Commit hatasında runtime'ın fail-stop sözleşmesi korunur; otomatik retry yapılmaz ve açık kurtarma için pre-tick checkpoint sunulur.
- Bekleyen olayların kanonik değer snapshot'ı, gelecek olayları da kapsayan replay/state-hash karşılaştırmasını mümkün kılar.

## 2. Faz ve yaşam döngüsü kabulü

- Due-events fazında vadesi gelmiş Pending olaylar (scheduled_tick, priority, stable_sequence) sırasıyla Claim edilir.
- Due-events sırasında veya bu faz tamamlandıktan sonra Post-simulation events başlamadan önce aynı tick'e eklenen olaylar Post-simulation events fazına yönlendirilir.
- Post-simulation events başladıktan sonra aynı tick'e olay eklemek reddedilir.
- Gelecek tick'e planlama kabul edilir; geçmiş tick'e ve daha önce commit edilmiş tick'e planlama reddedilir.
- Bir tick, vadesi gelmiş olayların tamamı Completed olmadan commit edilemez.
- Handler hatası/faz hatası sonrası scheduler durumu, olay kimlikleri ve sequence üretimi checkpoint'ten geri alınır.
- Commit hatası sonrası belirsiz dünya yan etkilerini otomatik tekrar etmemek için runtime fail-stop kalır. Kurtarma, çağıranın dünya durumunu uzlaştırıp pre-tick checkpoint'i açıkça kullanmasına bağlıdır.

## 3. Test kapsamı

Catch2/CTest kapsamı; EventId ve sequence ayrımı, taşma, sıralama, iptal, bekleyen tick sorgusu, Pending/Claimed/Completed geçişleri, aynı tick faz politikası, duplicate handler reddi, handler yürütme sırası, faz hatasında rollback/retry, commit fail-stop/kurtarma checkpoint'i, deterministik replay hash'i ve pending event snapshot sıralamasını içerir.

Özel pipeline senaryosu üç başlangıç olayı, Due fazında daha yüksek öncelikle oluşturulan aynı-tick olay, Post fazında aynı-tick ekleme reddi ve commit hatası sonrasında olayın pre-tick checkpoint'ten korunmasını kapsar.

## 4. CI doğrulaması

GitHub Actions run 46621993856, commit 8c67d97 için dört yapılandırmanın tamamını başarıyla bitirdi:

| Yapılandırma | Derleme | CTest |
|---|---:|---:|
| Ubuntu Debug | Başarılı | 78/78 |
| Ubuntu Release | Başarılı | 78/78 |
| Windows MSYS2 UCRT64 Debug | Başarılı | 78/78 |
| Windows MSYS2 UCRT64 Release | Başarılı | 78/78 |

**Toplam:** dört ayrı yapılandırmada 312 başarılı test çalıştırması. Yerel makinede değişiklik veya yerel test çalıştırması yapılmadı; kabul kanıtı GitHub Actions çıktısıdır.

## 5. Kapsam sınırları

Takvim, zaman atlaması, ActionSystem, NPC, ekonomi, crafting, savaş, save/load, payload serialization/persistence, multithread, SDL3 ve UI bu aşamanın dışında tutuldu. Handler ve sistem callback'lerinin keyfî dış yan etkileri scheduler checkpoint'i tarafından geri alınamaz; dünya değişiklikleri commit callback'inde atomik yayımlanacak şekilde hazırlanmalıdır.

## 6. Bağımsız denetim notu

Bu çalışma oturumunda Superpowers bağımsız denetim aracı erişilebilir değildi. Bu nedenle bağımsız denetim yapılmış olarak kaydedilmemiştir. Kod ve test kabulü, yukarıdaki dört yönlü CI doğrulamasına dayanmaktadır.

---

# 3. Kaynak belge: `docs/architecture/stage-5-world-calendar-plan.md`

# Aşama 5 — Dünya Takvimi Geliştirme Planı

- Durum: Plan
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Hedef dal: `feature/world-time-core`
- Ön koşullar: Aşama 1–4 teknik kabulü
- Dayanaklar:
  - [Dünya Zamanı Çekirdeği — Teknik Tasarım](world-time-core-complete.md#1-kaynak-belge-docsarchitectureworld-time-core-designmd)
  - [Eldoria Genel Mimari Belgesi](eldoria-architecture.md)
  - [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
  - [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)

## 1. Amaç

Aşama 5'in amacı, Eldoria'nın sabit takvim şablonunu ve World Instance başlangıç tarihini kullanarak `WorldTick` değerini deterministik biçimde takvim tarihine dönüştüren `WorldCalendar` altyapısını oluşturmaktır.

Bu aşama yeni bir zaman yürütme mekanizması oluşturmaz. `WorldClock` tek zaman otoritesi olmaya devam eder; dünya zamanını yalnızca `SimulationRuntime` ilerletir. Takvim yalnızca mevcut tick değerini yorumlar ve tarih bileşenlerini üretir.

Çalışma tek ve bütünlüklü bir geliştirme aşaması olarak yürütülecektir. Alt aşamalara bölünmeyecek ve kabul ölçütleri tamamlanmadan Aşama 6'ya geçilmeyecektir.

## 2. Kabul edilmiş takvim kuralları

Eldoria'nın standart takvim modeli aşağıdaki sabit kurallara dayanır:

1. Bir yıl tam olarak **360 gün** sürer.
2. Bir yılda **12 ay** bulunur.
3. Her ay tam olarak **30 gün** sürer.
4. Artık yıl, artık gün veya yıl uzunluğunu değiştiren istisna mekanizması bulunmaz.
5. Her ayın kendine ait, takvim verisinde tanımlanan özel bir adı bulunur.
6. Ay içindeki 30 günün her birinin kendine ait özel bir adı bulunur.
7. Yıl numarası sayısaldır ve yıllar sırayla ilerler.
8. Gün adları haftanın günleri değildir. Haftalık döngü bu aşamada tanımlanmayacaktır.
9. Ay ve gün adları kod içine sabitlenmeyecek; takvim tanımının verisi olarak taşınacaktır.
10. NPC diyalogları ve diğer oyun sistemleri tarih bileşenlerini kullanarak doğal tarih ifadeleri üretebilmelidir.
11. Ay ve gün adları bütün oturumlarda sabittir; prosedürel dünya başlangıcı bu adları değiştiremez.
12. Mevsimler sabit sırayla ve üçer aylık gruplar hâlinde belirlenir: 1–3. aylar İlkbahar, 4–6. aylar Yaz, 7–9. aylar Sonbahar, 10–12. aylar Kış.
13. Yılın ilk günü İlkbaharın ilk günü; yılın 360. ve son günü Kışın son günüdür. Her mevsim 90 gün sürer.

Örnek tarih ifadesi:

> En son seni 5. Yılın Bereket Ayı'nın Dolunay Günü'nde görmüştüm.

“Bereket Ayı” ve “Dolunay Günü” önceki konuşmada verilen örneklerdir; nihai özel adlar aşağıdaki Eldoria takvim sözlüğüyle belirlenmiştir. Bu adlar kurmaca Eldoria dilinin ilk standart kelime kümesidir. Adlar mevcut bir dilden alıntı olarak tasarlanmamıştır; bütün dünya dillerinde tesadüfi benzerlik bulunmadığı iddiası ise doğrulanmış kabul edilmez.

### 2.1. On iki ay adı

Ay adları yıl içindeki sıralarıyla şöyledir:

| Sıra | Ay adı | Mevsim |
|---:|---|---|
| 1 | Averun | İlkbahar |
| 2 | Zelvaya | İlkbahar |
| 3 | Noryeth | İlkbahar |
| 4 | Kavira | Yaz |
| 5 | Thalune | Yaz |
| 6 | Merovai | Yaz |
| 7 | Seyraka | Sonbahar |
| 8 | Vunelith | Sonbahar |
| 9 | Orzena | Sonbahar |
| 10 | Lyravon | Kış |
| 11 | Demeru | Kış |
| 12 | Qaselya | Kış |

### 2.2. Otuz gün adı

Her ayda aynı sırayla kullanılan 30 gün adı şöyledir:

| Gün | Özel ad | Gün | Özel ad | Gün | Özel ad |
|---:|---|---:|---|---:|---|
| 1 | Aruven | 11 | Koryn | 21 | Uvelis |
| 2 | Belthir | 12 | Lethai | 22 | Voryn |
| 3 | Cazora | 13 | Mavora | 23 | Welyra |
| 4 | Delyth | 14 | Neyrin | 24 | Xevora |
| 5 | Evrani | 15 | Othava | 25 | Ythalen |
| 6 | Feylor | 16 | Peryth | 26 | Zoravi |
| 7 | Gaveth | 17 | Qelun | 27 | Alyndor |
| 8 | Hyruna | 18 | Raveth | 28 | Brevai |
| 9 | Izelor | 19 | Sylora | 29 | Ceryn |
| 10 | Javeth | 20 | Tavrin | 30 | Doveth |

### 2.3. Adlandırma ve kullanım kuralları

- Ay ve gün adları takvim şablonunun sabit verisidir; oturum başlangıcına veya prosedürel dünya üretimine göre değiştirilemez.
- Gün adları haftanın günleri değildir. Her ayın 1–30 arasındaki tarih sırasını adlandırır; aynı 30 ad her ay yeniden kullanılır.
- Yazım biçimi, büyük/küçük harf standardı ve telaffuz sözleşmesi oyun verisi ve yerelleştirme katmanında tutarlı uygulanmalıdır.
- Bu 42 ad, Eldoria kurmaca dilinin başlangıç sözlüğüdür. Gelecekte bu dil genişletilirken mevcut adlar geriye dönük olarak değiştirilmemelidir.
- Tarih ifadesi örneği: “En son seni 5. Yılın Thalune Ayı'nın Othava Günü'nde görmüştüm.”

### 2.4. Eldoria kurmaca dili için dilsel temel

Bu takvimde kullanılan 12 ay adı ve 30 gün adı, Eldoria'ya özgü kurmaca dilin ilk standart kelime kümesini oluşturur. Bu adlandırma sistemi yalnızca takvim etiketleri olarak görülmemeli; ileride geliştirilecek dilin ses ve yazım geleneğinin başlangıç noktası olarak korunmalıdır.

Şimdilik belirlenen dilsel ilkeler bir tam gramer değil, başlangıç düzeyinde ses-biçim tasarım kurallarıdır:

- Kelimeler, bu sözlükte görülen ünlü-ünsüz dengesi ve hece akışıyla uyumlu biçimde türetilmelidir.
- Yazımda tutarlı harf-ses ilişkisi hedeflenmelidir; telaffuz ve vurgu kuralları dil tasarımının ileriki çalışmasında açıkça tanımlanacaktır.
- Yeni kelimeler mevcut 42 adla ses ve biçim bakımından uyumlu olmalı; rastgele harf dizileri olarak üretilmemelidir.
- Mevcut ay ve gün adları temel sözlük öğeleridir; ileride gramer geliştirilirken geriye dönük olarak değiştirilmemelidir.
- Henüz çoğul yapısı, isim hâlleri, iyelik, zaman/kip, fiil çekimi, sözdizimi veya türetme ekleri kararlaştırılmış değildir. Bunlar ileride ayrı ve tutarlı bir dil tasarımı çalışmasında belirlenecektir.

Gelecekte bu dil; kutsal metinler, dualar, ilahiler, kehanetler, kadim yazıtlar, hanedan ve kişi adları, coğrafi adlar, unvanlar ve kültürel terimler için ortak dilsel temel olacaktır. Bu tür içerikler oluşturulurken aynı ses-yazım kuralları ve daha sonra kararlaştırılacak gramer kullanılmalıdır. Eldoria dili için üretilecek her yeni özel ad, bu dilin söz varlığına aitmiş gibi tutarlı biçimde tasarlanmalıdır.

Bu bölüm, dilin tam gramerini veya kutsal metinlerin içeriğini Aşama 5 kapsamına almaz; yalnızca takvim adlarının gelecekteki dil tasarımında korunacak başlangıç sözlüğü olduğunu kayda geçirir.

## 3. Zaman çözünürlüğü ve tarih hesabı

ADR-0005 ve mevcut zaman çekirdeğiyle uyumlu standart zaman ölçeği korunur:

| Birim | Değer |
|---|---:|
| Tick / oyun içi saniye | 60 tick |
| Dakika | 60 saniye |
| Saat | 60 dakika |
| Gün | 24 saat |
| Ay | 30 gün |
| Yıl | 12 ay = 360 gün |

Buna göre standart takvimde:

- 1 gün = 86.400 oyun içi saniye = 5.184.000 tick
- 1 ay = 30 gün
- 1 yıl = 360 gün = 31.104.000 oyun içi saniye = 1.866.240.000 tick

Bu değerler takvim dönüşümünde tamsayı aritmetiğiyle ve taşma denetimiyle hesaplanacaktır. Kayan nokta, işletim sistemi saati, gerçek zaman beklemesi veya render FPS'si tarih hesabına katılmayacaktır.

## 4. Takvim veri modeli

Aşama kapsamında sürümlenmiş ve doğrulanabilir bir `WorldCalendarDefinition` sözleşmesi oluşturulacaktır. Tanım en az şu bilgileri taşımalıdır:

- Takvim kimliği ve sürümü.
- Tick/saniye, saniye/dakika, dakika/saat ve saat/gün oranları.
- Yıldaki ayların sıralı listesi ve her ayın adı.
- Her ayın gün sayısı.
- Ay içindeki günlerin sıralı ad listesi.
- Yılın ay sayısı ve toplam gün sayısı gibi doğrulanabilir türetilmiş değerler.
- Mevsimlerin ay aralıkları ve adları (İlkbahar, Yaz, Sonbahar, Kış).
- Takvim şablonundan ayrı olarak World Instance için belirlenen başlangıç takvim tarihi (yıl, ay, gün ve gün içi saat bileşenleri) ile bu tarihin bağlandığı başlangıç tick'i.

Standart Eldoria takvimi bu belgede tanımlanan 12 sabit ay adını ve 30 sabit gün adını kullanacaktır. Bu adlar oturumlar arasında değişmez ve prosedürel olarak üretilmez. Takvim kimliği ve sürümü bu sabit şablonun hangi sürümünün kullanıldığını belirler; farklı World Instance'lar aynı adlandırma ve mevsim şablonunu paylaşır.

Tanım, oluşturulduktan sonra takvim hesaplaması boyunca değişmez kabul edilmelidir. Çalışma anında tanımı sessizce değiştirmek, aynı tick'in farklı tarihler üretmesine yol açmamalıdır.

## 5. WorldCalendar dönüşüm modeli

`WorldCalendar`, kendisine verilen `WorldTick` değerini aşağıdaki tarih bileşenlerine dönüştürecektir:

- Sayısal yıl.
- Ay indeksi ve ay adı.
- Ay içi gün indeksi ve gün adı.
- Saat, dakika ve saniye.
- Gerekli görülen toplam yıl/gün gibi salt okunur türetilmiş alanlar.

Dönüşüm deterministik, salt okunur ve yan etkisiz olmalıdır. Takvim:

- `WorldClock` değerini değiştiremez.
- `SimulationRuntime` veya `SimulationScheduler` davranışını değiştiremez.
- Kendi tick sayacını veya bağımsız zaman otoritesini oluşturamaz.
- NPC, görev, ekonomi veya dünya simülasyonu kuralı yürütmez.

Tarih bileşenlerinin indeksleme sözleşmesi açık olmalıdır. Kullanıcıya ve oyun içeriğine sunulan yıl, ay ve gün numaraları 1 tabanlı olmalıdır; iç uygulama indeksleri farklıysa dönüşüm sınırı bunu açıkça yönetmelidir.

## 6. Prosedürel başlangıç tarihi ve tick referansı

Takvim şablonu sabittir; ancak yeni bir World Instance/oturumun başlayacağı takvim tarihi prosedürel olarak belirlenebilir. Örneğin bir oturum 2500. yılın Kış mevsiminde, başka bir oturum 1500. yılın Yaz mevsiminde başlayabilir. Başlangıç tarihi yıl, ay, gün ve gerekiyorsa gün içi saat bileşenleriyle açıkça temsil edilir.

Her World Instance kendi başlangıç takvim tarihine ve bu tarihe karşılık gelen başlangıç tick referansına sahip olur. Varsayılan ve önerilen sözleşme, yeni instance için `WorldTick = 0` değerinin o instance'ın prosedürel başlangıç tarihini göstermesidir. `WorldCalendar`, mevcut tick ile başlangıç tick'i arasındaki farkı başlangıç tarihine ekleyerek tarihi hesaplar. Böylece tick 0'ın evrensel olarak 1. yılın 1. günü olması gerekmez.

Başlangıç tarihi World Definition'ın sabit takvim şablonuna değil, World Instance/Session başlangıç durumuna aittir. Aynı World Definition'dan oluşturulan iki bağımsız oturum farklı başlangıç tarihleri alabilir; ay adları, gün adları ve mevsim eşlemesi ise değişmez. Başlangıç tarihi üretimi deterministik dünya/oturum oluşturma girdilerinden yapılmalı ve oluşturulan tarih açıkça saklanabilir bir veri alanı olarak sunulmalıdır.

Bu modelde epoch, her instance için başlangıç tick'i ile başlangıç takvim tarihi arasındaki eşlemedir. Takvim dönüşümü bu eşlemeyi salt okunur kullanır; `WorldClock` değerini değiştirmez.

## 7. World Definition ve World Instance sahipliği

- Sabit takvim şablonu (kimlik, sürüm, 12 ay adı, 30 gün adı ve mevsim eşlemesi) World Definition / World Foundation kapsamına aittir.
- Prosedürel başlangıç takvim tarihi ve başlangıç tick referansı World Instance / Session kapsamına aittir.
- World Instance, kullandığı World Definition'ın takvim şablonunu ve kendi başlangıç tarihini kullanarak tarih hesaplar.
- Aynı World Definition'ı kullanan birden fazla World Instance aynı takvim şablonunu paylaşabilir; ancak her instance farklı prosedürel başlangıç tarihi ve kendi `WorldClock` değeriyle bağımsız tarih üretir.
- Farklı World Instance'lar aynı WorldTick değerini farklı başlangıç tarihleri nedeniyle farklı takvim tarihlerine dönüştürebilir.
- Takvim, World Instance'ın saatini sahiplenmez veya ilerletmez.
- Bu aşamada save/load uygulaması yapılmaz. Persistence entegrasyonu Aşama 8 kapsamındadır; burada yalnızca ileride takvim kimliği/sürümü ve epoch referansının saklanabilmesine uygun açık veri sözleşmesi tanımlanır.

## 8. Doğrulama ve hata güvenliği

Takvim tanımı oluşturulurken en az şu koşullar doğrulanmalıdır:

- Kimlik ve sürüm geçerli olmalıdır.
- Ay sayısı tam olarak 12 olmalıdır.
- Her ay tam olarak 30 gün içermelidir.
- Her ay adı boş olmamalı ve aynı takvim içinde benzersiz olmalıdır.
- Her ayın 30 gün adı bulunmalıdır.
- Gün adları boş olmamalı ve gün adları listesinde benzersiz olmalıdır.
- Zaman birimi oranları sıfır olamaz ve hesaplanabilir olmalıdır.
- World Instance başlangıç tarihi geçerli, takvim aralıklarına uygun ve temsil edilebilir olmalıdır.
- Başlangıç tick referansı geçerli olmalı; tick farkı hesabı taşma güvenli yapılmalıdır.
- Mevsim eşlemesi dört mevsimi kapsamalı, çakışmasız ve boşluksuz biçimde 12 ayı üçer aylık gruplara ayırmalıdır.
- Türetilmiş gün/yıl/tick hesaplarında tamsayı taşması oluşmamalıdır.

Geçersiz tanım sessizce düzeltilmemeli veya varsayılan değerlerle örtülmemelidir; açık doğrulama hatası döndürmelidir.

## 9. Test kapsamı

Testler gerçek `sleep` veya sistem saatine dayanmayacaktır. Kontrollü `WorldTick` değerleriyle aşağıdakiler doğrulanacaktır:

- World Instance başlangıç tick'i ve prosedürel başlangıç tarihi eşlemesi.
- Farklı başlangıç yılları, ayları ve mevsimlerinden başlayan oturumlar.
- Başlangıç tarihinden ileri tick dönüşümü ve yıl sonundan yeni yılın ilk gününe geçiş.
- Mevsim sınırları: 1., 4., 7. ve 10. ayların ilk günü ile 3., 6., 9. ve 12. ayların son günü.
- Saniye, dakika, saat ve gün sınırları.
- 30. günün son anı ile sonraki ayın ilk anı.
- 12. ayın son anı ile sonraki yılın ilk anı.
- Birkaç yıl sonrasına doğru dönüşüm.
- 360 günlük yıl döngüsünün kesintisiz tekrarı.
- Ay ve gün adlarının doğru indekslerden alınması.
- Aynı takvim şablonunu kullanan bağımsız World Instance'ların farklı başlangıç tarihleriyle aynı tick için farklı tarihler üretebilmesi.
- Aynı girdilerin tekrarlı çalıştırmalarda aynı sonucu vermesi.
- Geçersiz tanımların reddedilmesi.
- En büyük tick ve aritmetik sınırlarında taşma güvenliği.
- Instance başlangıç tarihi, başlangıç tick'i ve takvim şablonu sürümü semantiğinin açıkça korunması.

## 10. Dokümantasyon ve CI

Aşama kapsamında:

- Takvim veri modeli ve dönüşüm sözleşmesi belgelenir.
- World Definition / World Instance sahiplik sınırı belgelenir.
- Bu belgede kesinleştirilen 12 ay ve 30 gün adı sürümlü takvim verisine eklenir.
- Gerekli mimari belge ve karar kayıtları güncellenir.
- Ubuntu Linux ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tamamında derleme ve testler başarılı olmalıdır.

## 11. Aşama dışı kapsam

Aşağıdakiler Aşama 5'te uygulanmayacaktır:

- Olay tabanlı zaman atlaması.
- Aksiyon ve faaliyet süreleri.
- Save/load uygulaması ve migration.
- Takvim veya saat kullanıcı arayüzü.
- NPC diyalog sisteminin kendisi; yalnızca tarih verisini tüketebilecek sözleşme sağlanır.
- Mevsim etkileri, hava durumu, tarım veya ekonomi kuralları (mevsim tarihinin hesaplanması bu aşamaya dahildir).
- Haftanın günleri veya haftalık döngü.
- Artık yıl/artık gün veya değişken yıl uzunluğu.

## 12. Aşama 5 kabul ölçütleri

Aşama 5 ancak aşağıdaki koşulların tamamı karşılandığında teknik olarak tamamlanmış sayılır:

1. World Definition tabanlı, kimlikli ve sürümlü takvim tanımı uygulanmış olmalıdır.
2. 12 ay × 30 gün = 360 gün kuralı doğrulamayla güvence altına alınmalıdır.
3. Averun, Zelvaya, Noryeth, Kavira, Thalune, Merovai, Seyraka, Vunelith, Orzena, Lyravon, Demeru ve Qaselya ay adları ile belgelenen 30 gün adı sürümlü takvim verisinde bulunmalıdır; adlar kod içine gömülmemelidir.
4. Her World Instance için prosedürel başlangıç takvim tarihi ve başlangıç tick referansı uygulanmış ve belgelenmiş olmalıdır.
5. Sabit 12 ay adı, 30 gün adı ve dört mevsimin üçer aylık eşlemesi takvim verisinde tanımlanmış olmalıdır; yılın ilk günü İlkbaharın ilk günü, son günü Kışın son günü olmalıdır.
6. `WorldCalendar`, `WorldTick` değerini taşma güvenli ve deterministik biçimde tarih bileşenlerine dönüştürmelidir.
7. Takvim `WorldClock` değerini veya SimulationRuntime yürütmesini değiştirmemelidir.
8. Aynı takvim şablonunu kullanan birden fazla bağımsız World Instance kendi başlangıç tarihleriyle doğru çalışmalıdır.
9. Sınır, mevsim geçişi, geçersiz tanım, çok yıllı dönüşüm ve taşma testleri tamamlanmalıdır.
10. Dokümantasyon güncellenmiş olmalıdır.
11. Ubuntu Linux ve Windows MSYS2 UCRT64 Debug/Release CI kapılarının tamamı başarılı olmalıdır.
12. Teknik kabul kaydı; dalı, commit'i, test sonuçlarını, CI çalıştırmalarını, kapsam dışı maddeleri ve varsa açık denetim notlarını içermelidir.
13. Bağımsız denetim yapılmışsa sonucu ayrıca kaydedilmelidir; yapılmamışsa yapılmış gibi raporlanmamalıdır.

**Çıkış kapısı:** Birden fazla WorldCalendar tanımı aynı monoton WorldTick çekirdeğini kullanarak doğru ve bağımsız tarih dönüşümü yapar; her World Instance kendi WorldClock değerine göre doğru takvim tarihini elde eder. Bu koşul ve diğer tüm kabul ölçütleri tamamlanmadan Aşama 6 başlatılamaz.

---

# 4. Kaynak belge: `docs/architecture/stage-5-world-calendar-acceptance.md`

# Aşama 5 — Dünya Takvimi Uygulama ve Kabul Kaydı

## 1. Sürümlü takvim verisi

Standart takvim şablonu kaynak kodundaki sabit isim dizilerinden yüklenmez. Tek doğruluk kaynağı:

`content/calendars/eldoria.standard.v1.calendar`

Dosya, `ELDORIA_CALENDAR` başlık kaydıyla format sürümünü, takvim kimliğini, takvim sürümünü ve 60/60/60/24 zaman oranlarını taşır. Format sürümü 2'de dört `SEASON` kaydı; kararlı mevsim kimliğini, veri içindeki kullanıcıya dönük gösterim etiketini ve ay aralığını birlikte taşır. Tek `DAY_NAMES` kaydı ortak 30 günlük ad döngüsünü, on iki `MONTH` kaydı ise sıralı ay adlarını taşır. Böylece mevsim gösterim adları da C++ koduna gömülmeden takvim varlığından yüklenir. `load_world_calendar_definition(std::istream&)` dosyayı doğrulayarak `WorldCalendarDefinition` üretir. Bilinmeyen kayıtlar, eksik alanlar, yinelenen başlıklar, eksik ay/mevsim kayıtları ve geçersiz sayısal alanlar açık hata verir.

Takvim tanımı kimlik ve sürüm taşır. Standart Eldoria verisi 12 ay × 30 gün = 360 gün kuralını, dört adet 90 günlük mevsimi ve değişmez ay/gün sözlüğünü uygular. 30 gün adı takvim tanımında tek bir ortak sıralı döngü olarak saklanır; her ay bu döngüyü kullanır. Böylece sözlük 12 kez tekrarlanmaz ve doğrulama 30 adın boş/tekrarlı olmamasını zorunlu kılar.

## 2. World Definition ve World Instance sahipliği

- `WorldDefinition` takvim şablonunu sahiplenir. Takvim tanımı oluşturulurken doğrulanır ve salt okunur erişim sunar. Copy/move assignment işlemleri silinmiştir; mutable alias üzerinden mevcut bir tanımın sonradan atanarak değiştirilmesi engellenir.
- `WorldInstance` paylaşılan `std::shared_ptr<const WorldDefinition>` referansını, kendi `WorldClock` örneğini ve kendi `WorldCalendarEpoch` değerini sahiplenir. Instance kopyalanamaz/taşınamaz; böylece aynı instance kimliğine ait saat otoritesi kazara çoğaltılamaz. Salt okunur `WorldCalendar` projeksiyonu instance başına bir kez oluşturulur.
- Yeni World Instance için `WorldTick = 0` başlangıç tick'idir. Yeni instance epoch'u sıfır dışı başlangıç tick'iyle oluşturulamaz.
- Aynı WorldDefinition birden fazla instance tarafından paylaşılabilir; başlangıç epoch'ları ve WorldClock örnekleri birbirinden bağımsızdır.
- `WorldInstance::calendar()` salt okunur tarih projeksiyonu oluşturur. `WorldClock` ilerletme yetkisi yine yalnızca `SimulationRuntime` üzerindedir.

Bu iki model bu aşamada yalnızca zaman/takvim sahipliğini ifade eden minimal modellerdir; genel dünya içeriği, bölge, varlık veya persistence modeli değildir.

## 3. Tick'ten takvime dönüşüm

Bir saniye 60 tick, dakika 3.600 tick, saat 216.000 tick ve gün 5.184.000 tick'tir. Yıl 360 gündür; her ay 30 gün, her mevsim 90 gündür. Kullanıcıya sunulan yıl, ay ve gün indeksleri 1 tabanlıdır.

`WorldCalendar` tanımın doğrulanmış değer kopyasını ve instance epoch'unu saklar. `date_at(tick)` önce `try_subtract` ile epoch farkını güvenli hesaplar; ardından tamsayı bölme/kalan işlemleriyle gün, yıl, ay, mevsim ve gün içi saati üretir. Kayan nokta, sistem saati, bekleme veya bağımsız sayaç kullanılmaz. Sonuçtaki ay/gün/mevsim etiketleri sahipli `std::string` değerleridir; mevsim gösterim etiketi doğrudan doğrulanmış takvim verisinden alınır ve takvim nesnesinin ömrüne bağlı dangling view oluşmaz.

Epoch öncesi tick, geçersiz tanım/epoch ve temsil edilemeyen yıl açık exception ile raporlanır. Tick/year aritmetiği sessiz sarma yapmaz.

## 4. Prosedürel başlangıç tarihi

`make_procedural_calendar_epoch`, dünya seed'i, kararlı instance anahtarı, yıl aralığı ve başlangıç tick girdilerinden deterministik epoch üretir. Aynı girdiler aynı epoch'u verir. Yeni World Instance oluşturulurken epoch'un başlangıç tick'i 0 olmalıdır. Başlangıç tarihi WorldDefinition'a değil, WorldInstance'a aittir.

## 5. Mimari sınırlar

`WorldClock` instance başına tek dünya zamanı otoritesidir. `SimulationRuntime` tek ilerletme yetkilisidir. `WorldCalendar` ve `WorldInstance::calendar()` saati ilerletmez veya değiştirmez. Takvim yalnızca mevcut tick'i yorumlar. SDL3/grafik bağımlılığı yoktur. Save/load ve migration Aşama 8 kapsamındadır.

## 6. Otomatik test kapsamı

Catch2/CTest testleri:
- 12 ay ve 30 gün adının tam sırası; her ayda aynı gün adı döngüsü,
- 360 günlük yıl, 90 günlük mevsimler ve bütün ay/mevsim/yıl sınırları,
- tick 0, bir tick, gün içi saat sınırları, gün/ay/mevsim/yıl ve çok yıllı ilerleme,
- farklı başlangıç tarihleriyle bağımsız World Instance'lar,
- aynı girdilerle deterministik prosedürel epoch,
- hatalı/eksik takvim veri kayıtları, mevsim gösterim etiketlerinin varlığı/benzersizliği ve mevsim sınırlarındaki doğru etiketler, geçersiz epoch ve yıl/tick sınırları,
- WorldClock'un takvim sorgusu nedeniyle değişmemesi.

Testler gerçek sleep veya sistem saati kullanmaz; kontrollü tick ve sabit takvim asset'i kullanır.

## 7. CI ve teknik kabul kaydı

Zorunlu CI matrisi Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug ve Windows MSYS2 UCRT64 Release yapılandırmalarından oluşur. Her yapılandırmada CMake configure, build ve CTest başarılı olmalıdır.

### Son doğrulama

- Çalışma dalı: `feature/world-time-core`
- Uygulama ve mimari doğrulama commit'i: `54225f3fcbcf000e354856d564f9cfb080c4d25a`
- GitHub Actions: [CI run #46644631699](https://github.com/trippes/eldoria_c-/actions/runs/46644631699)
- Ubuntu Debug: başarılı — 98/98 CTest
- Ubuntu Release: başarılı — 98/98 CTest
- Windows MSYS2 UCRT64 Debug: başarılı — 98/98 CTest
- Windows MSYS2 UCRT64 Release: başarılı — 98/98 CTest
- Dört yapılandırmada CMake configure, build ve CTest adımları başarılıdır.

### Bağımsız denetim durumu

Bağımsız bir insan/ayrı ajan kod denetimi bu çalışma oturumunda gerçekleştirilemedi. Uygulama sonrası ikinci teknik inceleme yapıldı; ancak bu inceleme bağımsız denetim olarak sunulmamaktadır. Bağımsız denetim maddesi açık kalır.

### Bilinen kapsam sınırları

- `WorldDefinition` ve `WorldInstance` bu aşamada yalnızca takvim ve zaman sahipliğini temsil eden minimal modellerdir; genel dünya içeriği modeli değildir.
- Takvim asset'inin dosya yolu/akışının uygulama başlangıcında çözülmesi çağıran katmanın sorumluluğundadır.
- Save/load, migration ve takvim sürümüyle persistence entegrasyonu Aşama 8 kapsamındadır.

### Teknik kabul sonucu

Takvim veri modeli, sabit sözlük, epoch sahipliği, deterministik dönüşüm, taşma/sınır güvenliği, otomatik testler, dokümantasyon ve dört zorunlu CI kapısı başarıyla tamamlanmıştır. Bağımsız denetim yapılmadığı açıkça kaydedilmiştir. Bu kayıt Aşama 5'in teknik uygulama kabulünü gösterir; Aşama 6'ya geçiş için ayrıca kullanıcı kararı gerekir.

## 8. Son teknik inceleme kaydı

- İnceleme tarihi: 2026-12-01
- İncelenen dal: `feature/world-time-core`
- İncelenen HEAD: `77e7aaddee7176b32913caefe132bc24b7198aa5`
- Kapsam: Aşama 5 planı, ADR-0006, takvim tanımı ve parser, epoch/tick dönüşümü, WorldDefinition/WorldInstance sahipliği, WorldClock/SimulationRuntime sınırı, otomatik testler ve önceki bulguların düzeltmeleri.
- Sonuç: İncelenen uygulamada yeni bir engelleyici hesaplama, sahiplik veya mimari ihlal tespit edilmedi. Önceki iki bulgunun (WorldDefinition assignment değişmezliği ve mevsim etiketlerinin veriye taşınması) düzeltildiği doğrulandı.
- C++ unsigned aritmetik ve sıfıra bölme davranışı, C++ Reference (cppreference) belgeleriyle karşılaştırıldı.
- Son CI: [GitHub Actions run #46653330811](https://github.com/trippes/eldoria_c-/actions/runs/46653330811)
  - Ubuntu Debug: başarılı — 98/98 CTest
  - Ubuntu Release: başarılı — 98/98 CTest
  - Windows MSYS2 UCRT64 Debug: başarılı — 98/98 CTest
  - Windows MSYS2 UCRT64 Release: başarılı — 98/98 CTest
- Teknik inceleme sonucu: engelleyici bulgu yok.
- Bağımsız denetim durumu: Ayrı bir insan/ajan tarafından bağımsız kod denetimi gerçekleştirilmedi. Bu inceleme uygulama sonrası teknik incelemedir ve bağımsız denetim yerine geçmez.
- Bu kayıt yalnızca teknik inceleme ve doğrulama kanıtını günceller; Aşama 5'in resmî kapanış kararı ve Aşama 6'ya geçiş kullanıcı onayına bağlıdır.

---

# 5. Kaynak belge: `docs/architecture/stage-6-event-based-time-skip-plan.md`

# Aşama 6 — Olay Tabanlı Zaman Atlaması Geliştirme Planı

- Durum: Plan
- Tarih: 2026-12-01
- Depo: trippes/eldoria_c-
- Hedef dal: feature/world-time-core
- Ön koşullar: Aşama 1–5 teknik kabulü ve Aşama 5 kullanıcı kapanış onayı
- Dayanaklar:
  - [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
  - [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)
  - [Dünya Zamanı Çekirdeği — Teknik Tasarım](world-time-core-complete.md#1-kaynak-belge-docsarchitectureworld-time-core-designmd)
  - [Aşama 4 — Zamanlanmış Olay Sistemi Kabul Kaydı](world-time-core-complete.md#2-kaynak-belge-docsarchitecturestage-4-scheduled-events-acceptancemd)
  - [Aşama 5 — Dünya Takvimi Uygulama ve Kabul Kaydı](world-time-core-complete.md#4-kaynak-belge-docsarchitecturestage-5-world-calendar-acceptancemd)

## 1. Amaç

Aşama 6'nın amacı, açıkça talep edilen bir oyun içi süreyi dünya olaylarını atlamadan ve normal simülasyonla aynı kuralları koruyarak ilerletebilen olay tabanlı zaman atlaması altyapısını oluşturmaktır. Bu altyapı ileride uyku, dinlenme, bekleme ve uygun uzun süreli faaliyetler tarafından kullanılabilir. Bu aşama söz konusu oyun aksiyonlarını veya ActionSystem'i uygulamaz; bunlar Aşama 7 kapsamındadır.

Zaman atlaması gerçek zaman beklemesi veya genel amaçlı 2x/4x/8x hız çarpanı değildir. İstenen dünya zamanı aralığı, zamanlanmış olay ve simülasyon sistem sınırlarında işlenir. Yalnızca açıkça kritik olarak sınıflandırılmış olaylar zaman atlamasını keser.

ADR-0006 gereği bu aşama tek ve bütünlüklü geliştirme çalışmasıdır; alt aşamalara bölünmez. Tüm kabul kriterleri tamamlanmadan Aşama 7'ye geçilmez.

## 2. Korunacak mevcut durum ve değişmezler

Bu çalışma mevcut uygulamanın üzerine eklenir. Önceki aşamaların dosyaları, testleri, davranışları veya commit geçmişi silinemez, yeniden yazılamaz ya da toplu biçimde geri alınamaz. Başlangıç referansı Aşama 5 kapanış dokümantasyonu commit'i `90286d6f059108b9a354fdbb16ae03f94bc7f2af` ve onun içerdiği uygulama commit'i `77e7aaddee7176b32913caefe132bc24b7198aa5` olacaktır. Uzak dalın gerçek HEAD'i başlangıçta doğrulanmalı; dal bu commit'lerden ilerideyse yeni HEAD korunmalıdır. Bu SHA'lar dalı geriye taşımak veya üzerine yazmak için kullanılamaz.

Bağlayıcı değişmezler:
1. Her World Instance için tek zaman otoritesi `WorldClock`'tur.
2. `WorldClock` değerini yalnızca `SimulationRuntime`, başarılı simülasyon yürütmesinin commit sınırında ilerletir.
3. Normal simülasyon 60 Hz sabit tick çözünürlüğünü korur; 1 tick = 1/60 oyun içi saniyedir.
4. Biriken tick politikası `carry` olarak kalır; zaman borcu sessizce silinmez.
5. Zaman atlamasının olay kaynaklı kesilme politikası `critical` olarak kalır.
6. Zaman atlaması `WorldClock`'a doğrudan hedef tick yazamaz.
7. Normal simülasyon ve zaman atlaması aynı pipeline fazlarını, olay sıralamasını, sistem kurallarını ve durum geçişlerini kullanır.
8. C++20, SDL3 bağımsız Core/Simulation katmanları ve Windows/Linux uyumluluğu korunur.
9. Testler gerçek `sleep`, sistem saati veya render FPS'sine dayanmaz.
10. `WorldCalendar` salt okunur tarih projeksiyonu olmaya devam eder; ikinci bir zaman otoritesi oluşturmaz.
11. `SimulationScheduler` olay kimliği, stable sequence, yaşam döngüsü, sıralama, checkpoint/rollback ve fail-stop sözleşmeleri korunur.

Bu kurallardan biri uygulama ihtiyacıyla çelişirse kodlama öncesinde çelişki açıklanmalı ve gerekiyorsa yeni ADR kabul edilmelidir. Mevcut karar sessizce değiştirilemez.

## 3. Kapsam

Aşama kapsamında:
- `TimeSkipController` veya mevcut mimariye uygun eşdeğer koordinasyon bileşeni.
- Açık zaman atlama isteği ve sonuç veri sözleşmeleri.
- Mevcut WorldTick'ten hedef tick hesaplama ve taşma güvenliği.
- `SimulationRuntime` üzerinden yürütme; WorldClock'a doğrudan saat yazımı olmaması.
- `SimulationScheduler` bekleyen olaylarına göre zaman aralığını segmentlere ayırma.
- Her segmentte mevcut `SimulationPipeline` faz ve sırasını kullanma.
- Kritik olay sınıflandırması ve kesilme sonucu.
- Kritik olmayan olayları işleyip zaman atlamasına devam etme.
- İlerleme, tamamlanma, kesilme, iptal ve hata sonuçlarının açık raporlanması.
- Deterministik testler, dokümantasyon ve dört yapılandırmalı CI.

Aşama 6 ActionSystem'i oluşturmaz. Zaman atlama isteği, Aşama 7'deki aksiyon sisteminin kullanabileceği bağımsız çekirdek API olarak tasarlanır.

## 4. İstek ve hedef tick hesabı

Zaman atlama isteği en az beklenen başlangıç WorldTick değerini, istenen süreyi veya hedef WorldTick'i ve gerekliyse kararlı istek sahibi kimliğini taşımalıdır. Süre tabanlı istekler 60 Hz sözleşmesine göre tamsayı aritmetiğiyle hedef tick'e dönüştürülür. Takvim gösterimi bu hesabın zaman otoritesi değildir.

Kurallar:
- Sıfır veya geçersiz süre reddedilir.
- `current_tick + requested_duration` taşma güvenli hesaplanır.
- İstek başlangıç tick'i yürütme anındaki WorldClock ile uyuşmalıdır; eski istek sessizce farklı aralığa uygulanmaz.
- Hedef tick mevcut tick'ten ileri olmalıdır.
- Hedefe ulaşma `completed` sonucudur.
- Gerçek zaman beklemesi, genel hız çarpanı ve offline ilerleme eklenmez.

## 5. Olay tabanlı segmentleme ve yürütme

Zaman atlaması mevcut tick ile hedef tick arasını tek bir büyük saat güncellemesi olarak işlemez. Önerilen akış:
1. TimeSkipController mevcut WorldClock değerini ve isteğin başlangıç koşullarını doğrular.
2. SimulationRuntime isteği sahiplenir ve hedef tick'i doğrular.
3. SimulationScheduler üzerinden sıradaki bekleyen olay tick'i sorgulanır.
4. İlerleme aralığı hedef tick veya sıradaki olay sınırından hangisi önceyse ona göre belirlenir.
5. Aralık mevcut SimulationPipeline faz/sıra sözleşmesiyle işlenir. Olayın vadesi geldiği tick'te Due-events ve Post-simulation events kuralları normal pipeline üzerinden uygulanır.
6. Handler'lar ve sistemler normal yürütmedeki aynı deterministik sıralamayı kullanır.
7. Kritik olay yoksa sonraki segmente devam edilir.
8. Hedefe ulaşılırsa tamamlanır; kritik olay varsa olayın bulunduğu tick başarıyla commit edildikten sonra kesilir.

Hedef tick'e zamanlanmış olaylar, mevcut pipeline sözleşmesindeki gibi o tick'e geçişin tanımlı olay fazında işlenir. Zaman atlaması fazları atlayamaz veya olayları başka sıraya taşıyamaz.

### 5.1. Toplu/özet ilerleme güvenliği

ADR-0005 ve teknik tasarım, normal tick yürütmesiyle eşdeğerliği kanıtlanabilen sistemlerde toplu ilerlemeye izin verir. Aşama 6 bu olanağı açık bir sözleşmeye bağlamalıdır:
- Sistem aralık bazlı ilerlemeyi açıkça desteklediğini bildirmedikçe güvenli varsayılan tick tick normal yürütmedir.
- Toplu ilerleme yalnızca aynı başlangıç durumu ve girdilerde normal tick yürütmesiyle aynı gözlemlenebilir sonucu ürettiği testlerle güvence altındaysa kullanılabilir.
- Toplu ilerleme sırasında scheduler'a bildirilmemiş ara olay üretilemez. Ara olay sınırları önceden bildirilir veya sistem toplu ilerlemeye uygun olmadığını belirtir.
- Toplu ilerleme deterministik olmalı; duvar saati, gerçek sleep, platforma bağlı davranış veya sırasız container dolaşımı kullanmamalıdır.
- Eşdeğerlik kanıtlanamıyorsa normal tick yürütmesine dönülür.
- Performans amacıyla simülasyon kuralı atlanamaz veya yaklaşıklaştırılamaz.

Toplu ilerleme API'sinin mevcut pipeline transaction/commit sözleşmesine bağlanması uygulama öncesi kod incelenerek kesinleştirilmelidir. WorldClock'u doğrudan değiştiren ayrı fast-forward yolu oluşturulamaz. Gerekli görülürse ADR-0005/ADR-0006 ile çelişki çözülmeden uygulamaya başlanmaz.

## 6. Kritik olay ve kesilme politikası

Kesilme politikası `critical`'dır. Her zamanlanmış olay atlamayı durdurmaz. Kritiklik yalnızca olay türüne sabitlenmemelidir; aynı tür bir olay bir durumda oyuncuyu etkileyebilir, başka durumda uzak ve önemsiz olabilir. Sınıflandırma, olay kaydı ve gerekli salt okunur dünya bağlamını kullanan deterministik politika/handler sözleşmesiyle yapılmalıdır.

Kritik olay örnekleri: oyuncuya doğrudan saldırı, oyuncunun bulunduğu yerde doğrudan tehlike, oyuncunun hayatta kalmasını veya derhal müdahalesini gerektiren acil durum.

Kritik olmayan olay örnekleri: oyuncuyla doğrudan ilişkisi olmayan uzak bölge olayları ve oyuncunun müdahalesini gerektirmeyen sıradan dünya olayları.

Zorunlu davranışlar:
1. Kritik olmayan olaylar işlenir ve tek başına atlamayı kesmez.
2. Kritik olay normal olay/pipeline kurallarıyla işlenir; atlanmaz.
3. Kritik olayın bulunduğu tick başarıyla commit edildikten sonra atlama kesilir.
4. Aynı tick'te birden fazla olay varsa scheduler sıralaması korunur. Tick commit bütünlüğü için o tick'e ait gerekli olay/faz işlemleri tamamlanır; sonra kesilme raporlanır.
5. Hedefe ulaşma ve kritik olay nedeniyle kesilme ayrı sonuçlardır.
6. Handler/pipeline/commit hatası kritik kesilme değildir; mevcut rollback ve fail-stop sözleşmeleri uygulanır.
7. Kritiklik aynı girdilerde deterministik olmalıdır.

Gerçek savaş, sağlık, düşman veya tehlike sistemleri bu aşamada uygulanmaz; yalnızca gelecekte kritik olay bildirebilecek genişletilebilir sözleşme sağlanır.

## 7. İptal, hata ve kısmi ilerleme

Bir zaman atlaması birden fazla başarılı simülasyon commit'i içerebilir; isteğin tamamı tek atomik dünya transaction'ı sayılmaz.
- Açık çağıran iptali güvenli tick/segment commit sınırında uygulanabilir.
- İptal, daha önce commit edilmiş ilerlemeyi geri almaz.
- Son başarıyla commit edilmiş tick korunur ve sonuçta raporlanır.
- Faz hatasında Aşama 4 scheduler checkpoint/rollback sözleşmesi uygulanır.
- Commit hatasında SimulationRuntime fail-stop kalır; otomatik retry yapılmaz.
- Denetleyici hata sonrasında saati ilerletmez veya başarısız segmenti kendiliğinden tekrar yürütmez.
- Sonuç; hedef tick, son başarılı tick, durma nedeni ve hata bilgisini ayırt eder.
- İptal, kritik olay ve teknik hata ayrı sonuç türleridir.

## 8. Aşama 7 ve 8 ile sınırlar

Aşama 6'da yapılmayacaklar:
- ActionSystem ve oyuncu/NPC aksiyon yaşam döngüsü.
- Uyku, dinlenme, bekleme veya üretim aksiyonlarının oyun kuralı uygulamaları.
- NPC, savaş, sağlık, ekonomi, tarım, ekoloji veya fraksiyon sistemleri.
- Kritik olayların gerçek oyun içeriği ve savaş/tehlike kaynakları.
- Save/load, persistence, migration ve devam eden zaman atlaması isteğinin kayıt/yükleme desteği.
- UI, animasyon, ses, bildirim veya SDL3 entegrasyonu.
- Genel hız çarpanı ve offline ilerleme.

Aşama 7, ActionSystem'in bu aşamanın zaman atlama sözleşmesini kullanmasını; Aşama 8 ise persistence sorumluluklarını ele alacaktır.

## 9. Test stratejisi

Testler kontrollü tick, sabit olay girdileri, sahte saat ve deterministik test sistemleri kullanır. Gerçek sleep, sistem saati, render FPS veya platform zamanlayıcısı kullanılmaz.

En az şu senaryolar doğrulanmalıdır:
- Saniye/dakika/saat sürelerinin 60 Hz tick karşılıkları; sıfır/geçersiz süre ve hedef tick taşması.
- İstek başlangıç tick'inin değişmesi ve eski isteğin reddi.
- Olay yokken hedefe ulaşma; aralık ortasında olay; farklı tick'lerde olaylar; aynı tick'te çoklu olay.
- Handler'ın geleceğe olay eklemesi; Due-events/Post-simulation events faz politikası; geçmiş tick'e planlama reddi.
- Olayların EventOrderKey sırasıyla ve yalnızca bir kez işlenmesi.
- Kritik olmayan olayın işlenip atlamanın sürmesi.
- Kritik olayın kendi tick'inde işlenip commit edilmesi ve ardından atlamanın kesilmesi.
- Aynı tick'te kritik ve kritik olmayan olaylar; bağlama göre değişen kritiklik.
- Normal tick yürütmesi ile zaman atlamasının son WorldTick, scheduler snapshot, sistem izi, RNG ve durum hash'i bakımından eşitliği.
- Toplu ilerlemeyi desteklemeyen sistemde tick tick fallback; destekleyen sistemde referans yürütmeyle eşdeğer sonuç.
- Aralık içinde olay üretme veya olay sınırı bildirme sözleşmesi.
- Güvenli sınırda iptal ve iptal öncesi commit edilmiş ilerlemenin korunması.
- Faz hatasında scheduler rollback; commit hatasında fail-stop ve otomatik retry olmaması.
- Son başarılı tick'in doğru raporlanması ve denetleyicinin WorldClock'u doğrudan değiştirememesi.
- İki World Instance'ın bağımsız zaman atlaması ve birbirinin olaylarından etkilenmemesi.

## 10. Dokümantasyon ve CI

Gerekli belgeler en az şu konuları açıklamalıdır: istek/sonuç veri sözleşmesi; TimeSkipController/SimulationRuntime sınırı; olay segmentleme algoritması; kritik olay sınıflandırması; toplu ilerleme eşdeğerliği ve fallback; iptal/kısmi ilerleme/rollback/fail-stop; normal yürütme eşdeğerlik testleri; Aşama 7/8 kapsam sınırları.

Zorunlu CI matrisi:
- Ubuntu Linux — Debug
- Ubuntu Linux — Release
- Windows MSYS2 UCRT64 — Debug
- Windows MSYS2 UCRT64 — Release

Dört yapılandırmada CMake configure, build, CTest ve mevcut kalite kontrolleri başarılı olmalıdır. Önceki aşamaların testleri korunmalı ve çalıştırılmalıdır.

## 11. Aşama 6 kabul ölçütleri

Aşama 6 ancak aşağıdakilerin tamamı sağlandığında teknik olarak tamamlanmış sayılır:
1. Zaman atlama isteği ve sonuç veri sözleşmeleri uygulanmıştır.
2. Hedef tick hesabı 60 Hz ölçeğine uygun ve taşma güvenlidir.
3. Zaman atlaması yalnızca SimulationRuntime üzerinden yürütülür; WorldClock'a doğrudan hedef tick yazılmaz.
4. Zaman aralığı bekleyen olay sınırlarına göre segmentlenir.
5. SimulationPipeline fazları ve SimulationScheduler sıralama/yaşam döngüsü sözleşmeleri korunur.
6. Kritik olmayan olaylar işlenir ve tek başına atlamayı kesmez.
7. Kritik olay kendi tick'inde işlenip commit edildikten sonra atlama kesilir.
8. Aynı tick olaylarında deterministik sıra ve commit bütünlüğü korunur.
9. Normal tick yürütmesiyle aynı girdilerde aynı gözlemlenebilir sonuç üretilir.
10. Toplu ilerleme yalnızca eşdeğerliği kanıtlanan sistemlerde kullanılır; diğerlerinde güvenli fallback vardır.
11. İptal, kısmi ilerleme, faz hatası, commit hatası ve fail-stop sonuçları ayrılmıştır.
12. Denetleyici WorldClock, Scheduler veya pipeline iç durumunu yetkisiz değiştiremez.
13. Birden fazla World Instance bağımsız çalışır.
14. Otomatik ve önceki aşamaların regresyon testleri başarılıdır.
15. Dokümantasyon tamamlanmıştır.
16. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI kapıları başarılıdır.
17. Çalışma yalnızca feature/world-time-core dalında commit edilmiş ve uzak dala gönderilmiştir.
18. Teknik kabul kaydı commit, test/CI kanıtı, kapsam dışı maddeler ve açık sorunları içerir.
19. Bağımsız denetim sonucu ayrı kaydedilir; yapılmadıysa yapılmış gibi sunulmaz.

**Çıkış kapısı:** Normal simülasyon ve zaman atlaması aynı olay/sistem kurallarıyla aynı başlangıç ve girdilerde aynı sonucu üretir. Zaman atlaması yalnızca hedefe ulaştığında veya açıkça kritik olayla karşılaştığında durur. Tüm kabul ölçütleri tamamlanmadan Aşama 7 başlatılamaz.

## 12. Geliştirme başlangıç kontrol listesi

- [ ] Aktif dalın `feature/world-time-core` olduğu doğrulanır.
- [ ] Uzak dal HEAD'i ve çalışma ağacının durumu raporlanır.
- [ ] `main` dalına geçilmez ve `main` üzerinde değişiklik yapılmaz.
- [ ] Aşama 5 kapanış commit'leri ve sonradan eklenmiş bütün değişiklikler korunur.
- [ ] Aşama 4 scheduler ve pipeline entegrasyonu yeniden incelenir.
- [ ] Mevcut testler ve CI tabanı doğrulanır.
- [ ] Tasarımın ADR-0005/ADR-0006 ile çelişmediği gösterilir.
- [ ] Uygulama, test, dokümantasyon ve CI tek bütünlüklü Aşama 6 çalışması olarak yürütülür.

Bu belge yalnızca Aşama 6 planıdır; uygulama, kod değişikliği veya Aşama 6'nın başlatıldığı anlamına gelmez.

---

# 6. Kaynak belge: `docs/architecture/stage-6-event-based-time-skip-design.md`

# Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Tasarımı

- Durum: Uygulama tasarımı
- Dal: `feature/world-time-core`
- İlgili plan: [Aşama 6 geliştirme planı](world-time-core-complete.md#5-kaynak-belge-docsarchitecturestage-6-event-based-time-skip-planmd)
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

---

# 7. Kaynak belge: `docs/architecture/stage-6-event-based-time-skip-acceptance.md`

# Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Kabul Kaydı

- Durum: **Teknik uygulama, denetim bulgusu düzeltmeleri ve zorunlu CI doğrulaması tamamlandı; bağımsız ayrı reviewer bulunamadı; resmî aşama kapanışı kullanıcı onayı bekliyor.**
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Dal: `feature/world-time-core`
- Bağlayıcı plan başlangıç HEAD'i: `dc7e156e51b53098a066ff1d97d01102cfbbd181`
- Son uygulama commit'i: `a8156595ee9fab3fa158f0370292047a5bc27182`
- Son test-kapsamı commit'i: `b4f5be2228052e73adc579803cb45f1d0076af0e`
- Nihai kod/test CI: [GitHub Actions #46666259262](https://github.com/trippes/eldoria_c-/actions/runs/46666259262)

## 1. Teslim edilen dosyalar

Yeni dosyalar:
- `include/eldoria/simulation/time_skip_controller.hpp`
- `src/simulation/time_skip_controller.cpp`
- `tests/simulation/time_skip_tests.cpp`
- `docs/architecture/stage-6-event-based-time-skip-design.md`
- `docs/architecture/stage-6-event-based-time-skip-acceptance.md`

Güncellenen dosyalar:
- `include/eldoria/simulation/simulation_runtime.hpp`
- `src/simulation/simulation_runtime.cpp`
- `include/eldoria/simulation/simulation_scheduler.hpp`
- `include/eldoria/simulation/scheduled_event_pipeline.hpp`
- `CMakeLists.txt`
- `tests/CMakeLists.txt`

ADR-0005, ADR-0006, Aşama 4 kabul kaydı, Aşama 5 planı/kabul kaydı ve Aşama 6 bağlayıcı planı değiştirilmedi. Önceki aşamalara ait dosya silinmedi; plan HEAD'inden itibaren karşılaştırmada silinmiş dosya bulunmuyor.

## 2. Mimari ve uygulama kararları

- `TimeSkipRequest` beklenen başlangıç tick'ini, pozitif süre tick'ini ve isteğe bağlı requester kimliğini taşır.
- Saniye/dakika/saat dönüşümleri 60 Hz üzerinden tamsayı çarpımıyla yapılır. Sıfır süre, geçersiz birim, çarpım/target taşması ve stale başlangıç reddedilir.
- `TimeSkipResult` tamamlandı, kritik olayla kesildi, iptal edildi ve hata sonuçlarını ayırır; son başarılı commit tick'ini raporlar.
- `TimeSkipController`, yalnızca aynı `ScheduledEventPipeline` örneğiyle bağlı `SimulationRuntime` üzerinden çalışır. Pipeline erişimi salt okunurdur.
- Runtime'ın normal tick'i ve zaman atlama tick'i aynı ortak `execute_tick` yolunu, aynı yedi pipeline fazını ve aynı commit sınırını kullanır. Controller WorldClock'a hedef tick yazamaz.
- Segment sonu hedef tick ile scheduler'ın sıradaki Pending olay tick'inin küçüğüdür. Her tick'ten sonra scheduler tekrar sorgulanır; handler veya sistem tarafından eklenen daha erken gelecek olay yeni segment sınırı olur.
- Kritik sınıflandırıcı her olayın kendi handler'ından hemen önce çağrılır. Aynı tick'teki önceki handler'ların dünya bağlamında yaptığı değişiklikler sonraki olay sınıflandırmasına yansır.
- Kritik olayın handler'ı, aynı tick'in kalan olayları ve Post-simulation events fazı normal sırayla yürütülür. Yalnızca tick başarıyla commit edilip WorldClock ilerledikten sonra atlama kesilir.
- Faz hatası rollback; commit hatası fail-stop üretir. Controller otomatik retry yapmaz.
- İptal yalnızca tick commit sınırlarında uygulanır; daha önce commit edilmiş ilerleme korunur.
- İstek kabul edilmeden önce bağlı monoton saat son örnekten istek anına kadar örneklenir. Bu aralık tam tick borcu oluşturursa zaman atlaması reddedilir; carry ve kesirli kalıntı korunur.
- Gerçek zaman carry tick borcu atlama aralığına karıştırılmaz veya silinmez.
- Monoton baseline yalnızca atlama sonunda yenilenir; atlama sırasında harcanan duvar saati süresi sonraki normal carry'ye ikinci kez eklenmez.
- Bu aşamada eşdeğerliği kanıtlanmış toplu ilerleme sistemi bulunmadığından bütün tick'ler normal pipeline üzerinden yürütülür.

## 3. Test kapsamı

Yeni Catch2 kapsamı: **29 test vakası**. Önceki aşamaların 98 CTest vakası korunmuştur. Toplam CTest sayısı her yapılandırmada **127** olmuştur.

Yeni testler şunları kapsar:
- Saniye/dakika/saat dönüşümü; sıfır/geçersiz süre ve taşma.
- Hedef tick ve stale başlangıç doğrulaması.
- Olay bulunmayan aralık, tek olay, farklı tick'lerde olaylar ve aynı tick'te çoklu olay.
- Handler'ın geleceğe olay eklemesi ve yeni olay sınırının yeniden değerlendirilmesi.
- Deterministik sıra ve olayların tek kez tamamlanması.
- Kritik olmayan olaydan sonra devam; kritik olayın işlenip commit edildikten sonra kesilmesi.
- Aynı tick'te kritik ve sıradan olayların tamamlanması.
- Olay türü/payload/dünya bağlamına göre kritiklik; önceki sıralı handler'ın bağlam etkisinin sonraki sınıflandırmaya yansıması.
- Kritik olayın hedef tick ile aynı tick'e denk gelmesi.
- Normal tick yürütmesiyle WorldTick, scheduler pending snapshot/lifecycle, sistem izi, RNG devam durumu ve durum hash'i eşdeğerliği.
- Güvenli tick-by-tick fallback.
- İlk tick öncesi ve kısmi ilerleme sonrası iptal.
- Faz rollback, commit fail-stop, son başarılı tick ve otomatik retry olmaması.
- Pending real-time carry, pause ve pipeline sahipliği sınırları.
- İstek sınırında örneklenmemiş gerçek zamanın carry'ye alınması; tam tick borcunda reddetme ve kesirli carry'nin korunması.
- Atlama süresinin çift sayılmaması ve monoton baseline davranışı.
- Farklı epoch kullanan iki World Instance'ın bağımsız ilerlemesi.

Testlerde gerçek `sleep`, sistem saati veya render FPS kullanılmadı. Monoton saat senaryoları sahte saatle yürütüldü.

## 4. CI doğrulaması

Son kod/test commit'i `b4f5be2228052e73adc579803cb45f1d0076af0e` için GitHub Actions run `46666259262` başarılıdır:

| Yapılandırma | CMake configure | Build | CTest |
|---|---:|---:|---:|
| Ubuntu Linux Debug | Başarılı | Başarılı | 127/127 |
| Ubuntu Linux Release | Başarılı | Başarılı | 127/127 |
| Windows MSYS2 UCRT64 Debug | Başarılı | Başarılı | 127/127 |
| Windows MSYS2 UCRT64 Release | Başarılı | Başarılı | 127/127 |

Toplam: dört yapılandırmada 508 başarılı test çalıştırması. [Nihai kod/test CI kaydı](https://github.com/trippes/eldoria_c-/actions/runs/46666259262).

Geliştirme sırasında ilk iki CI denemesinde test beklentisi kaynaklı hatalar görüldü: saniye/tick birimi karışıklığı, hedef tick senaryosu ve hata enjeksiyonunun ilk tick'te gerçekleşmesi. Bunlar düzeltildi. Sonraki doğrulamalar ve nihai run başarılıdır; başarısız ilk denemeler saklanmamıştır.

## 5. Commit geçmişi

Bütün commit'ler yalnızca `feature/world-time-core` dalına, force push veya geçmiş yeniden yazımı olmadan gönderildi:

1. `d1f11712e98b8cdcab3a030156b084f5a590a42e` — ilk uygulama ve test/dokümantasyon iskeleti
2. `d7134c791ea2162318487c14c33362fc968df48a` — rollback ve eşdeğerlik testlerinin güçlendirilmesi
3. `199712fa014d43f6b5cb59cd55f292bf4453860c` — kritik hedef tick test biriminin düzeltilmesi
4. `bccc078856f48a5c1643d39dae8e33adf24242af` — olay handler'ı öncesi kritik sınıflandırma
5. `af3afd3a68375ca4cf46214044a71fb485dbdfb9` — yalnızca commit edilmiş segmentlerin sayılması
6. `cd3d29b009dfd8dc49da32f9716ff08ef2313250` — monoton baseline ve carry güvenliği
7. `e983777c3283642fb4fe2d1c60560c72ae60b67d` — kesirli carry regresyon testi
8. `09e2713825fdfcd87ba533978e5b3a7e181e64bb` — pipeline erişiminin salt okunur yapılması
9. `5faaec7d15855980c2d005c2e1da81ad9a7a9122` — aynı tick olaylarının sıralı bağlamla sınıflandırılması
10. `f0a0cef7377f11c27385b0aff5d58faf778a08d3` — stale istek sonucunda hedef tick'in korunması
11. `f2a81bee4e479efb08aed96f76b5b0ec337db45d` — istek sınırındaki örneklenmemiş zaman için RED regresyon testleri
12. `a8156595ee9fab3fa158f0370292047a5bc27182` — istek sınırında monotonic örnekleme ve carry kaybının giderilmesi
13. `b4f5be2228052e73adc579803cb45f1d0076af0e` — pending event payload'ın eşdeğerlik snapshot/hash testlerine eklenmesi

## 6. Teknik ikinci inceleme ve bağımsız denetim

Superpowers `requesting-code-review`, `systematic-debugging`, `test-driven-development` ve `verification-before-completion` becerilerinin kontrol listeleri kullanılarak ek bir salt-okunur kod incelemesi yapıldı. Bu inceleme ayrı bir reviewer ajanı tarafından yürütülmediğinden bağımsız denetim değildir. İncelemede ele alınan konular:
- WorldClock'un yalnızca Runtime commit'iyle ilerlemesi.
- Runtime'ın normal/time-skip ortak tick yolu.
- Scheduler sıralaması, olay yaşam döngüsü ve pipeline fazları.
- Aynı tick olaylarının tamamlanması ve kritik kesilme sırası.
- Faz rollback ve commit fail-stop.
- Taşma, stale request, pending carry ve monotonic baseline.
- Normal simülasyon eşdeğerliği ve çoklu World Instance izolasyonu.
- Önceki aşama dosyalarının/kararlarının korunması.

İncelemede bulunan ve giderilen test/semantik bulguları bu kaydın CI bölümünde belirtilmiştir. Son uygulama CI'sinde engelleyici derleme veya test hatası yoktur.

**Bağımsız denetim sınırı:** Superpowers becerileri erişilebilirdi; ancak bu oturumun araç yüzeyinde ayrı reviewer subagent dispatch özelliği bulunmadığından bağımsız reviewer çalıştırılamadı. Yapılan inceleme Superpowers rehberli aynı-oturum kod incelemesidir; bağımsız denetim veya ayrı ajan onayı olarak sunulmaz. Ayrıntılı bulgular [Aşama 6 teknik inceleme raporunda](world-time-core-complete.md#8-kaynak-belge-docsarchitecturestage-6-technical-reviewmd) kayıtlıdır.

## 7. Açık sınırlar ve kapsam dışı konular

- Toplu ilerleme uygulanmadı. Uzun zaman atlamaları tick-by-tick yürütüldüğünden büyük aralıklar CPU açısından pahalı olabilir; eşdeğerlik kanıtlanmadan hızlı yol eklenmeyecektir.
- API bu aşamada senkron çalışır; UI/frame-budget entegrasyonu bu aşamanın kapsamı değildir.
- Gerçek savaş, sağlık, NPC, oyuncu tehlikesi veya kritik oyun olayı kaynakları eklenmedi. Yalnızca genişletilebilir sınıflandırma sözleşmesi sağlandı.
- ActionSystem, uyku/dinlenme/bekleme ve faaliyet oyun kuralları Aşama 7 kapsamındadır.
- Save/load, persistence, migration ve devam eden atlama isteğinin saklanması Aşama 8 kapsamındadır.
- SDL3, UI, ses, bildirim, offline ilerleme ve genel hız çarpanı eklenmedi.
- Bu çalışma ortamında yerel depo checkout'u/yerel çalışma ağacı görünür değildi. Bu nedenle kullanıcının makinesindeki commit edilmemiş yerel dosyalar için `git status` doğrulaması yapılamadı. Uzak GitHub dalı ve commit geçmişi doğrulandı.

## 8. Nihai teknik değerlendirme

Aşama 6'nın uygulama kapsamı, 29 yeni test, önceki 98 testin korunması, dokümantasyon ve dört zorunlu CI yapılandırması tamamlandı. Son kod/test commit'i dört yapılandırmada 127/127 test ile doğrulandı. İncelemede tespit edilen carry kaybı ve pending event payload test kapsamı bulguları giderildi.

Teknik uygulama sonucu: **başarılı**.
Bağımsız ayrı reviewer sonucu: **çalıştırılamadı; bu nedenle bağımsız denetim iddiası yok**.
Superpowers rehberli teknik inceleme sonucu: **iki bulgu giderildi; açık kritik/önemli bulgu kalmadı**.
Resmî aşama kapanışı: **kullanıcı onayı bekliyor**.

Bu kayıt teknik uygulama ve doğrulama kanıtıdır. Aşama 6'nın resmî kapanışı kullanıcı onayı olmadan yapılmayacak; Aşama 7 başlatılmayacaktır.

---

# 8. Kaynak belge: `docs/architecture/stage-6-technical-review.md`

# Aşama 6 — Teknik Kod İncelemesi

- Depo: `trippes/eldoria_c-`
- Dal: `feature/world-time-core`
- İnceleme başlangıç noktası: `8d1a973ca6ce80e0f7de454c44e8be5b706afd2a`
- Son kod/test commit'i: `b4f5be2228052e73adc579803cb45f1d0076af0e`
- İnceleme tarihi: 2026-12-01
- Kapsam: Aşama 6 planı, ADR-0005/0006, zaman çekirdeği tasarımı, Aşama 4 scheduler/pipeline, Aşama 5 takvim sahipliği, TimeSkipController, Runtime entegrasyonu, Catch2 testleri ve CMake/CTest yapılandırması.

## 1. İnceleme yöntemi ve araç sınırı

Superpowers'ın şu becerileri kullanıldı:
- `requesting-code-review`: plan uyumu, mimari, hata yönetimi, test ve üretime hazırlık kontrol listesi.
- `systematic-debugging`: bulgunun kök nedenini izleme ve tekrar üretme.
- `test-driven-development`: önce regresyon testleri ekleme, RED sonucunu gözleme, sonra düzeltme.
- `verification-before-completion`: başarı iddialarını yeni CI kanıtıyla doğrulama.

Superpowers beceri yönergeleri ayrı bir reviewer subagent dispatch edilmesini öngörür. Bu oturumun araç yüzeyinde subagent dispatch aracı bulunmadı. Bu nedenle ayrı bir ajan veya insan reviewer çalıştırılmadı. Bu belge **Superpowers rehberli aynı-oturum teknik incelemesidir; bağımsız denetim raporu değildir.**

Context7 ile resmi dokümantasyon çapraz kontrolü:
- `/catchorg/catch2`: Catch2 v3 `catch_discover_tests` ile test vakalarının CTest'e keşfedilip kaydedilmesi.
- `/kitware/cmake`: `enable_testing()` ve `add_test()` gereksinimleri.
- Projede `include(Catch)` + `catch_discover_tests(eldoria_time_tests)` ve üst seviyede `enable_testing()` kullanımı bu sözleşmeyle uyumludur.
- Kaynaklar: [Catch2 CMake integration](https://github.com/catchorg/Catch2/blob/devel/docs/cmake-integration.md), [CMake enable_testing](https://cmake.org/cmake/help/latest/command/enable_testing.html), [CMake add_test](https://cmake.org/cmake/help/latest/command/add_test.html).

## 2. Güçlü yönler

- WorldClock ilerlemesi Runtime'ın ortak tick/commit yolunda kalıyor; TimeSkipController doğrudan saat yazmıyor.
- Normal tick ve zaman atlama aynı yedi pipeline fazını kullanıyor.
- Scheduler olay sıralaması, yaşam döngüsü ve rollback checkpoint'i korunuyor.
- Kritik sınıflandırma her olayın handler'ından önce ve sıralı bağlamla yapılıyor.
- Kritik tick'in kalan olayları ve Post-simulation events fazı tamamlanıp commit edilmeden atlama kesilmiyor.
- Commit hatası fail-stop; otomatik retry yok.
- Toplu ilerleme eşdeğerliği kanıtlanmadığı için güvenli tick-by-tick yürütme kullanılıyor.
- CMake/Catch2/CTest entegrasyonu Context7 belgeleriyle tutarlı.

## 3. Bulgular

### TS-01 — Önemli — İstek anına kadar örneklenmemiş gerçek zaman kaybı

- İlk tespit edilen dosya: `src/simulation/time_skip_controller.cpp`
- Kök neden: Denetleyici, yalnızca `pending_ticks()` değerini kontrol edip zaman atlama başlangıcında monoton baseline'ı yeniliyordu. Son Runtime örneği ile istek anı arasında geçen gerçek zaman henüz biriktiriciye alınmadıysa bu aralık baseline yenilenirken kayboluyordu. Kesirli tick de kaybolabiliyordu.
- RED kanıtı: `f2a81bee4e479efb08aed96f76b5b0ec337db45d` commit'indeki iki yeni regresyon testi, eski uygulamada GitHub Actions run [46665464386](https://github.com/trippes/eldoria_c-/actions/runs/46665464386) içinde başarısız oldu:
  - örneklenmemiş 20 ms aralığının bir tam tick borcu üretip isteği reddettirmesi,
  - örneklenmemiş 8 ms kesirinin zaman atlaması sonrasında 9 ms ile bir tick oluşturacak biçimde korunması.
- Düzeltme: `a8156595ee9fab3fa158f0370292047a5bc27182` commit'inde, bağlı monoton saat istek kabul edilmeden önce örnekleniyor. Tam tick borcu oluşursa istek reddediliyor ve carry korunuyor. Başlangıçta ikinci baseline reset kaldırıldı; yalnızca atlama sonunda baseline yenileniyor.
- Sonuç: **Giderildi.** Düzeltme CI run [46665855246](https://github.com/trippes/eldoria_c-/actions/runs/46665855246) ile dört yapılandırmada 127/127 test olarak doğrulandı.

### TS-02 — Küçük — Eşdeğerlik hash'i bekleyen olay payload'ını kapsamıyordu

- Dosya: `tests/simulation/time_skip_tests.cpp`
- Sorun: Pending event karşılaştırması kimlik/sıralama/tür alanlarını kontrol ediyordu; durum hash'i payload schema sürümü ve byte içeriğini hash'lemiyordu. Böylece snapshot eşdeğerliği iddiası payload alanı için eksik kalıyordu.
- Düzeltme: `b4f5be2228052e73adc579803cb45f1d0076af0e` commit'inde bekleyen olay test payload'ı boş olmayan bir byte içeriyor; doğrudan snapshot karşılaştırması schema ve byte dizisini kontrol ediyor; kanonik hash de olay türü, schema sürümü ve payload byte'larını içeriyor.
- Sonuç: **Giderildi.** Son kod/test CI run [46666259262](https://github.com/trippes/eldoria_c-/actions/runs/46666259262) dört yapılandırmada 127/127 test ile başarılı.

## 4. Kontrol edilen mimari başlıklar

- WorldClock yetkisi: Runtime dışından ilerletilemiyor.
- Runtime entegrasyonu: aynı `execute_tick` yolu.
- Scheduler sıralaması: `(scheduled_tick, priority, stable_sequence)`.
- Pipeline fazları: yedi faz sırası korunuyor.
- Kritik olay: handler öncesi sınıflandırma; aynı tick'in tamamı ve commit sonrasında kesilme.
- Taşma: süre çarpımı, hedef tick ve tick artışı kontrollü.
- Rollback/fail-stop: faz hatası rollback; commit hatası fail-stop; retry yok.
- Instance izolasyonu: saat ve scheduler instance başına bağımsız.
- Takvim: salt okunur projeksiyon; epoch dünya tick ilerlemesini değiştirmiyor.
- CMake/CTest: test discovery ve kayıt akışı resmi belgelerle uyumlu.

## 5. İnceleme dışında bırakılan davranışlar

- ActionSystem, uyku/dinlenme/bekleme oyun kuralları: Aşama 7.
- Save/load, persistence, migration: Aşama 8.
- Gerçek savaş/sağlık/NPC/tehlike olay kaynakları: bu aşamanın kapsamı dışında.
- UI, SDL3, ses, bildirim, offline ilerleme ve genel hız çarpanı: bu aşamanın kapsamı dışında.
- Çoklu iş parçacığı: çekirdek scheduler/pipeline tasarımı tek iş parçacıklı.

## 6. Sonuç

Bu incelemede bir önemli davranış hatası ve bir küçük test kapsamı eksiği tespit edildi; ikisi de regresyon testiyle giderildi. Son kod/test commit'i dört CI yapılandırmasında 127/127 test geçti.

**Aynı-oturum teknik inceleme kararı:** Giderilmemiş kritik veya önemli bulgu tespit edilmedi.

**Bağımsız denetim kararı:** Ayrı reviewer subagent çalıştırılamadığı için bağımsız denetim tamamlanmış sayılmaz. Kullanıcıya bağımsız onay verilmiş gibi sunulamaz.

---

# 9. Kaynak belge: `docs/architecture/stage-7-action-time-infrastructure-plan.md`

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
  - [Dünya Zamanı Çekirdeği — Teknik Tasarım](world-time-core-complete.md#1-kaynak-belge-docsarchitectureworld-time-core-designmd)
  - [Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Tasarımı](world-time-core-complete.md#6-kaynak-belge-docsarchitecturestage-6-event-based-time-skip-designmd)
  - [Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Kabul Kaydı](world-time-core-complete.md#7-kaynak-belge-docsarchitecturestage-6-event-based-time-skip-acceptancemd)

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

---

# 10. Kaynak belge: `docs/architecture/stage-7-action-time-design.md`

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

---

# 11. Kaynak belge: `docs/architecture/stage-7-action-time-acceptance.md`

# Aşama 7 — Aksiyon Zaman Altyapısı Teknik Kabul Kaydı

- Depo: `trippes/eldoria_c-`
- Çalışma dalı: `feature/world-time-core`
- Plan başlangıç commit'i: `fa8469434619ebfca25828c837d8441b49405776`
- Dört platform CI'siyle doğrulanan kod/test commit'i: `a4a0688eeac361a83882dfc725f830d809a6a979`
- Plan başlangıç commit'inden bu kod/test commit'ine kadar 30 commit vardır. Teknik tasarımın tick-wide transaction açıklaması daha sonra ayrı bir dokümantasyon commit'i olarak güncellenmiştir; bu belge güncellemesi kaynak kodu değiştirmez.
- Tarih: 2026-12-01
- Teknik durum: **Uygulama, otomatik testler, dokümantasyon ve zorunlu CI tamamlandı**
- Resmî aşama kapanışı: **Kullanıcı tarafından 2026-12-01 tarihinde onaylandı; Aşama 7 resmen kapatıldı**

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
- Tick'in input sınırında ActionSystem'in aktörleri, kanal kapasiteleri, aksiyon örnekleri, komut kuyruğu, terminal outbox'ı ve sayaçları checkpoint'e alınır. Faz hatasında tüm tick içi ActionSystem mutasyonları geri alınır; tick öncesi kabul edilmiş komutlar retry için korunur.
- Commit hatasında da ActionSystem checkpoint'i geri yüklenir; Runtime fail-stop kalır ve otomatik tekrar yapılmaz. Scheduler/world commit'in olası harici etkileri otomatik tekrar edilmez.
- Terminal outbox drain işlemi tick transaction'ı boyunca reddedilir.
- Callback reentrancy, progress gerilemesi, callback failure/exception ve kayıtlı olmayan aktör durumları açıkça ele alınır.
- ActionSystem tick lifecycle metotları yalnızca ActionSystemPipeline tarafından çağrılabilir.

## 3. Test doğrulaması

Yeni Catch2 test dosyası: `tests/simulation/action_system_tests.cpp`

**36 yeni test** · **163 toplam CTest**

36 yeni test; tanım/payload doğrulaması, kimlik güvenliği ve taşma, WorldInstance izolasyonu, tek ActionSystem yaşam döngüsü, sabit/değişken süre sınırları, terminal tekilleştirme, kanal kapasitesi, komut sıralaması, critical interruption, stale actor, callback güvenliği, tick-wide rollback/fail-stop, due-event aksiyon oluşturma tekrarı, commit hatasında aksiyon durumunun geri yüklenmesi, pause, time-skip segment sınırı ve normal/time-skip eşdeğerliğini kapsar.

Aşama 6 kabul kaydındaki 127 test korunmuştur. Yeni 36 test ile toplam CTest sayısı 163'tür. Zaman testleri gerçek sleep, sistem saati veya render FPS kullanmaz.

## 4. Zorunlu CI

**4/4 yapılandırma başarılı**

CI ile doğrulanan kod/test commit'i `a4a0688eeac361a83882dfc725f830d809a6a979` için GitHub Actions çalışması:

[C++ CI — Run 46738970260](https://github.com/trippes/eldoria_c-/actions/runs/46738970260)

| Yapılandırma | Configure | Build | CTest |
|---|---|---|---:|
| Ubuntu Debug | Başarılı | Başarılı | 163/163 |
| Ubuntu Release | Başarılı | Başarılı | 163/163 |
| Windows MSYS2 UCRT64 Debug | Başarılı | Başarılı | 163/163 |
| Windows MSYS2 UCRT64 Release | Başarılı | Başarılı | 163/163 |

Tüm dört iş başarılı sonuçlandı. Sonuçlar ilgili commit'in CI kayıtlarından doğrulandı.

## 5. Dokümantasyon ve araç doğrulaması

- `docs/architecture/stage-7-action-time-design.md`: mimari, lifecycle diyagramı, tick semantiği, deterministik komut/kanal politikası, pipeline transaction akışı, time-skip ve açık kapsam sınırları.
- Bu kabul kaydı: uygulama, test, CI ve açık sınırlar.
- Context7 ile Catch2 v3 `Catch2::Catch2WithMain`/`catch_discover_tests`, CMake/CTest `include(CTest)` ve `add_test`, C++20 `std::span`, `std::map::swap`, `std::vector::swap` ve `std::optional::reset` sözleşmeleri kontrol edildi.
- Ayrı teknik kaynak kodu denetiminde, aksiyon fazından önceki event/world fazlarında yapılan ActionSystem mutasyonlarının faz rollback'iyle geri alınmadığı tespit edildi. Tick-wide checkpoint ve commit-failure restore mekanizması eklendi; iki regresyon testi tüm dört CI yapılandırmasında geçti.

**Bağımsız denetim notu:** Bu oturumda Superpowers aracı/bağımsız reviewer ajanı erişilebilir değildi. Dolayısıyla Superpowers denetimi veya harici reviewer denetimi yapılmış gibi raporlanmıyor. Buna karşılık Context7 belge doğrulaması ve kaynak kodun ayrı teknik incelemesi yapıldı; bulunan işlem bütünlüğü açığı düzeltilerek 163 test ve dört platform CI'sı ile doğrulandı.

## 6. Açık sınırlar

- ActionTerminalEvent outbox bellek içidir. Outbox tüketicisi bildirimi bir sonraki uygun scheduler tick'ine yönlendirir. Save/load ve outbox persistence Aşama 8 kapsamındadır.
- Değişken progress callback'lerinin deterministik ve dış yan etkisiz olması sözleşmedir; callback'in yakaladığı bağımlılıkların ömrü ActionDefinition/ActionSystem'den uzun olmalıdır.
- Bu aşama altyapı sağlar; uyku/dinlenme, crafting, kaynak toplama, inşa, savaş/sağlık, NPC AI, ekonomi, UI/HUD ve persistence davranışı eklemez.
- Uzun süreli aksiyonların en erken sabit hedef tick'i üst seviye koordinatörün TimeSkipRequest kararı için sunulur; ActionSystem kendi başına zaman atlaması başlatmaz.

## 7. Dal ve kapanış disiplini

Çalışma yalnızca `feature/world-time-core` üzerinde yürütüldü. Plan başlangıç commit'inden CI ile doğrulanan kod/test commit'ine commit zinciri 30 commit ilerledi; tasarım ve kabul belgeleri daha sonra ayrı dokümantasyon commit'leriyle güncellendi; karşılaştırmada silinen dosya yoktur. Merge, rebase, cherry-pick, force push veya başka dala geçiş yapılmadı. `main` dalına yazılmadı.

Kullanıcı yerel çalışma ağacında değişiklik olmadığını ve doğru dalda bulunduğunu doğruladı. GitHub bağlantısı uzak dalı doğrulayabildi; yerel checkout HEAD/SHA'sı bu bağlantıdan bağımsız olarak okunmadı.

**Aşama 7 resmen kapatılmıştır.** Kullanıcı, 2026-12-01 tarihinde teknik kabul sonuçlarını onaylamıştır. Bu kapanış yalnızca Aşama 7'yi kapsar; Aşama 8'in planlanması veya başlatılması için ayrıca talimat beklenecektir.

---

# 12. Kaynak belge: `docs/architecture/stage-8-save-load-plan.md`

# Aşama 8 — Kayıt/Yükleme Entegrasyonu Geliştirme Planı

- Durum: Plan taslağı
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Zorunlu çalışma dalı: `feature/world-time-core`
- Ön koşul: Aşama 7 resmen kapalı
- İlgili kararlar: ADR-0005, ADR-0006

## 1. Amaç

Aşama 1–7 boyunca oluşturulan dünya zamanı çekirdeğinin devam ettirilebilir durumunu güvenli, sürümlü ve deterministik biçimde kalıcılaştırmak; yükleme sonrasında aynı World Instance'ın aynı simülasyon durumundan devam etmesini sağlamak.

Bu aşama genel oyun dünyasının bütün varlıklarını kaydetme aşaması değildir. Mevcut depoda henüz genel World Foundation/entity/population/economy kayıt modeli bulunmadığından, Aşama 8 öncelikle mevcut zaman çekirdeği durumunu ve açıkça kayıt sağlayıcısı olarak kaydedilmiş simülasyon devam durumlarını kapsar. Gelecekteki dünya sistemlerinin aynı sözleşmeye eklenebilmesi için genişletilebilir bir persistence sınırı kurulur.

## 2. Bağlayıcı mimari değişmezler

- Her World Instance için tek otoriter saat `WorldClock` olmaya devam eder.
- WorldClock'u yalnızca `SimulationRuntime` ilerletir; serializer veya loader saati doğrudan değiştiremez.
- Yükleme, yeni bir World Instance'ı doğrulanmış snapshot'tan kontrollü biçimde kurar; mevcut canlı instance'ın ortasında alan alan değiştirilmesi yasaktır.
- 60 Hz, carry, critical, C++20, SDL3 bağımsızlığı, Windows/Linux uyumluluğu ve deterministik tek iş parçacıklı yürütme korunur.
- Save/load, normal simülasyon ve TimeSkipController için alternatif yürütme yolu oluşturmaz.
- Gerçek zaman/monoton saat sayaçları, render FPS ve oyun kapalıyken geçen süre dünya zamanı olarak kaydedilmez veya yükleme sırasında eklenmez.
- Aşama 1–7 davranışları geriye dönük regresyon testleriyle korunur.

## 3. Mevcut depo durumundan çıkan kapsam

Mevcut dal ağacında zaman çekirdeği için WorldClock, WorldInstance, WorldDefinition, WorldCalendar, SimulationRuntime, SimulationScheduler, ScheduledEventPipeline, DeterministicRng, DeterministicStateHasher, TimeSkipController ve ActionSystem bulunuyor. Mevcut ağaçta genel amaçlı SaveGame/serializer/persistence modülü bulunmuyor.

Aşama 8, bu mevcut bileşenlerin kalıcı durum sözleşmelerini ve birleştirilmiş SaveGame akışını eklemelidir. Henüz bulunmayan dünya varlıkları veya oyun sistemleri için sahte/boş veri modelleri üretilmemelidir.

## 4. Kaydedilecek ve yeniden kurulacak durum

### 4.1 SaveGame üst bilgisi ve dünya referansları

- Save format kimliği ve şema sürümü.
- Save üretici/uygulama sürümü ve gerekli simülasyon protokolü sürümü.
- World Definition kararlı kimliği ve sürümü.
- Dünya üretim seed'i/algoritma sürümü/parametre referansları mevcut WorldDefinition sözleşmesinde varsa; yoksa bu aşamada uydurulmuş alanlar eklenmez, eksik sözleşme tasarımda açıkça ele alınır.
- WorldCalendar kimliği, tanım sürümü ve epoch referansı.
- World Instance kimliği (kararlı bir instance kimliği bu aşamada tanımlanacaksa).
- WorldTick.

### 4.2 Zamanlanmış olay sistemi

- Bekleyen EventRecord kayıtları: EventId, scheduled tick, priority, stable sequence, event type, payload schema version ve payload bytes.
- Sonraki EventId ve stable sequence üretimini güvenli biçimde sürdürecek sayaç/taşma durumu.
- Olay handler fonksiyonları veya pointer/callback nesneleri kaydedilmez; yüklemede event type kimlikleri kayıtlı handler registry ile çözülür.
- Yükleme sırasında bilinmeyen event type, desteklenmeyen payload sürümü, geçmiş tick veya çakışan kimlik sessizce atlanmaz; açık hata/uyumluluk sonucu üretilir.
- Tick ortasında claimed event kaydı alınmaz. Save yalnızca scheduler'ın dış-tick/commit edilmiş güvenli sınırında alınır.

### 4.3 ActionSystem

- ActorId kayıtları ve tekrar kullanılmama garantisini koruyacak kimlik durumu.
- ActionInstance kayıtları: ActionId, actor, ActionDefinition kararlı kimliği/sürümü, lifecycle, start/target/last-processed tick, progress, payload schema version ve payload bytes, terminal reason.
- Kanal kapasite yapılandırmaları, ActionId/command sequence sayaçları.
- Henüz tüketilmemiş ActionTerminalEvent outbox kayıtları.
- ActionDefinition callback/fonksiyon nesneleri kaydedilmez; yüklemede kayıtlı immutable definition registry ile çözülür.
- Değişken progress callback'leri ve yakaladıkları çalışma zamanı bağımlılıkları serileştirilmez.
- Yükleme sonrası terminal olayların iki kez yayınlanması veya tamamlanmış aksiyonun tekrar çalıştırılması engellenir.
- ActionSystem snapshot'ı yalnızca tick transaction'ı dışında, outbox drain ve callback yürütmesi sürmüyorken alınır.

### 4.4 Runtime ve zaman atlama

- WorldTick dışında normal simülasyonun devamı için gerçekten gerekli Runtime carry durumu (pending whole ticks ve fractional carry) tasarımda açıkça tanımlanıp korunmalıdır.
- MonotonicClock örnek değeri ve platform sayaç baseline'ı kaydedilmez. Yükleme sonrasında yeni baseline kurulur; yükleme/uygulama kapalı kalma süresi world time'a eklenmez.
- Pause ve fail-stop durumlarının kayıt politikası tanımlanır. Faulted Runtime normal oyuna devam edemez; bozuk/faulted snapshot sessizce sağlıklı duruma dönüştürülmez.
- TimeSkipRequest/TimeSkipResult ve sürmekte olan zaman atlamasının güvenli devam noktası için Aşama 6 sözleşmesi incelenir. Zaman atlaması yalnızca tick commit sınırında duraklatılıp kaydedilebilir; işlem ortası callback/stack durumu serileştirilmez.
- Zaman atlaması devam durumu desteklenemiyorsa, save isteği güvenli commit sınırında reddedilmeli veya açıkça tamamlanmış/iptal edilmiş sonuçla sonlandırılmalıdır; sessizce hedefe atlanmaz.

### 4.5 Deterministik RNG ve kayıt sağlayıcıları

- DeterministicRng state (state ve increment) kullanan kayıtlı her RNG akışı için korunur.
- RNG stream'leri kararlı kimlikle tanımlanır; pointer adresi, global statik sıra veya unordered container iterasyonuna dayanılmaz.
- DeterministikStateHasher mevcut durumun kanonik karşılaştırılması için kullanılabilir; FNV-1a 64 digest kriptografik bütünlük veya güvenlik doğrulaması olarak sunulmaz.
- Gelecek simülasyon sistemleri için açık, sıralı ve sürümlü snapshot participant/provider sözleşmesi tanımlanır. Provider'lar yalnızca kendi sahip oldukları devam durumunu verir; başka sistemin özel verisini doğrudan okuyamaz.

## 5. Save/Load işlem sözleşmesi

### Save

1. İstek, simülasyon tick'i dışında veya tanımlı güvenli commit sınırında kabul edilir.
2. Aktif tick transaction'ı, scheduler claim'i, ActionSystem callback'i veya outbox drain varsa save snapshot alınmaz.
3. Bütün provider'lar deterministik sırayla doğrulanmış snapshot üretir.
4. Snapshot önce bellekte tamamen hazırlanır ve kendi iç tutarlılığı doğrulanır.
5. Dosyaya yazım geçici dosya üzerinden yapılır; yazım ve flush başarılı olduktan sonra hedef dosya platforma uygun atomik replace/rename işlemiyle değiştirilir.
6. Hata halinde önceki geçerli save korunur; yarım veya bozuk save başarı olarak raporlanmaz.

### Load

1. Dosya boyutu, başlık, format kimliği, şema sürümü, checksum/ bütünlük alanı ve tüm uzunluk sınırları doğrulanır.
2. Snapshot tamamen decode edilir; hiçbir canlı WorldInstance henüz değiştirilmez.
3. WorldDefinition, WorldCalendar, event handler registry, ActionDefinition registry ve provider sürümleri doğrulanır.
4. Bilinmeyen zorunlu alan/tür/sürüm, duplicate ID, sayaç çakışması, geçersiz tick ilişkisi ve bozuk payload reddedilir.
5. Yeni WorldInstance ve sistem durumları staging aşamasında kurulur.
6. Bütün kurulum ve cross-reference kontrolleri başarılı olursa yüklenen instance oyun oturumuna tek işlem olarak teslim edilir.
7. Başarısız yükleme mevcut aktif oturumu ve mevcut save dosyasını değiştirmez.

## 6. Sürümleme, uyumluluk ve migration

- Save formatı ve her bileşenin payload şeması açık sürüm taşır.
- İlk sürüm için desteklenen migration politikası ve minimum uyumlu sürüm tanımlanır.
- Aynı sürüm doğrudan yüklenir; desteklenen eski sürümler deterministik migration adımlarından geçer.
- Gelecek sürümden gelen save, bilinmeyen zorunlu alan veya desteklenmeyen schema sürümü güvenli biçimde reddedilir.
- Migration kaynak dosyayı yerinde değiştirmez; yeni snapshot staging dosyasına yazılır ve doğrulandıktan sonra atomik olarak yayımlanır.
- Migration testleri eski fixture dosyalarını kullanır; yalnızca aynı sürümde encode/decode testi yeterli kabul edilmez.

## 7. Determinizm ve bütünlük

Aynı snapshot ve aynı uyumlu içerik/definition registry ile yüklenen iki bağımsız instance aynı kanonik simülasyon durumuna sahip olmalıdır. Yüklemeden sonra aynı kontrollü tick/event girdileri yürütüldüğünde WorldTick, scheduler olayları, ActionSystem lifecycle/outbox, RNG state ve kayıtlı provider state aynı sonuçları vermelidir.

Serileştirme alan sırası, map sırası, byte order, string encoding, integer genişliği ve uzunluk sınırları açıkça tanımlanır. Ham C++ object memory, padding, pointer veya platform bağımlı struct dump'ı kullanılmaz.

Checksum/integrity algoritması bozulma tespiti için seçilir; kriptografik güvenlik iddiası ancak uygun kriptografik algoritma ve tehdit modeli ayrıca tasarlanırsa yapılabilir.

## 8. Hata politikası

- Dosya açma/yazma/flush/rename hatası save'i başarısız kılar; önceki save korunur.
- Bozuk, eksik, aşırı büyük veya uyumsuz dosya load'u başarısız kılar.
- Deserialize sırasında kısmi nesne durumu dışarı açılmaz.
- Bilinmeyen event/action/provider türü varsayılan davranışla yok sayılmaz.
- Kimlik ve sequence sayaçları sarılmaz; taşma açıkça hata verir.
- Save sırasında canlı sistemler mutasyona uğratılmaz.
- Load sırasında aktif WorldInstance kısmen değiştirilmez.
- Hatalar yapılandırılmış, test edilebilir sonuç kodlarıyla raporlanır; yalnızca serbest metin karşılaştırmasına dayalı test yazılmaz.

## 9. Kapsam dışı

- Genel dünya coğrafyası, chunk, entity, NPC, popülasyon, ekonomi, envanter ve oyuncu karakteri verilerinin tamamının kaydedilmesi (bu modeller henüz bu depoda mevcut değil).
- UI save/load ekranı, slot menüsü, thumbnail, bulut kayıt, platform hesabı veya Steam entegrasyonu.
- Offline progress ve oyun kapalıyken dünya zamanı ilerletme.
- Çok oyunculu/network snapshot, rollback netcode ve eşzamanlı kayıt.
- Şifreleme, anti-cheat veya güvenilmeyen save dosyasına karşı güvenlik sandbox'ı.
- Genel-purpose mod/content migration aracı; yalnızca zaman çekirdeğinin zorunlu schema/definition uyumu.
- Çok iş parçacıklı serializer veya paralel simülasyon.

## 10. Teknik tasarımda kesinleştirilecek kararlar

Uygulamaya başlamadan önce aşağıdaki noktalar gerçek kaynak kod ve Context7 belgeleri üzerinden karara bağlanmalıdır:

1. Save container formatı: sabit başlıklı canonical binary mi, yoksa sürümlü metin formatı mı? Mevcut bağımlılıklar, taşınabilirlik, payload byte sözleşmeleri, okunabilirlik ve test kolaylığı karşılaştırılmalı; gerekçesiz yeni bağımlılık eklenmemeli.
2. Dosya yazımında Windows ve POSIX için atomik replace, flush ve dayanıklılık garantilerinin ortak soyutlaması.
3. Runtime pending tick/fractional carry'nin tam snapshot temsili ve monotonic baseline yeniden kurma sözleşmesi.
4. TimeSkipController işleminin dışarıdan gözlemlenebilir devam snapshot'ı gerektirip gerektirmediği; mevcut synchronous API ile güvenli save sınırının nasıl sağlanacağı.
5. WorldDefinition kimliği/sürümü ve ActionDefinition/Event handler registry kimliklerinin mevcut API'lere nasıl ekleneceği.
6. RNG akışlarının sahibi/registry'si; bu aşamada yalnızca gerçekten kayıtlı RNG state'leri mi kapsanacak?
7. Save format sürümleme ve migration kapsamı; ilk sürümün minimum destek politikası.
8. Maksimum dosya/payload/collection boyutları ve bellek tahsisi güvenlik sınırları.
9. Checksum algoritması ve kanonik byte stream tanımı.
10. WorldInstance'in yüklenmiş snapshot'tan kurulması için güvenli factory/restore API'si; private clock mutasyonunu genel API olarak açmadan nasıl yapılacağı.

Bu kararlar uygulama sırasında rastgele seçilmemeli; `stage-8-save-load-design.md` belgesinde açıkça gerekçelendirilmelidir.

## 11. Test ve kabul kriterleri

### Temel round-trip

- Yeni WorldInstance başlangıç snapshot'ı kaydedilip yüklenir; WorldTick ve calendar epoch/definition referansları korunur.
- Aynı WorldDefinition'dan oluşturulmuş iki bağımsız instance'ın save/load durumları birbirinden bağımsız kalır.
- Pending scheduler event kayıtları, payload, kimlik, sıra ve sonraki ID/sequence üretimi korunur.
- ActionSystem accepted/running/terminal state, progress, payload, channel capacity, sayaçlar ve outbox korunur.
- Kayıtlı RNG akışları state restore sonrası aynı devam dizisini üretir.
- Runtime pending whole ticks/fractional carry restore politikası test edilir; wall-clock baseline yeniden kurulur.
- TimeSkip devam/ret politikası ve save sınırı test edilir.
- Kayıtlı provider'lar kararlı sırada serialize/deserialize edilir.

### Determinizm ve idempotency

- Save → load → aynı tick/event girdileri → aynı kanonik state hash.
- Aynı snapshot iki ayrı WorldInstance'a yüklenirse bağımsız ilerler.
- Olay/aksiyon terminal bildirimi iki kez yayınlanmaz; aynı ödül/terminal etkiyi yeniden üretmek için bu altyapı idempotency anahtarını korur.
- Yüklemeden sonra sabit süreli aksiyon hedef tick'inde yalnızca bir kez tamamlanır.
- Scheduler claimed event veya ActionSystem transaction ortası snapshot alınamaz.

### Bozuk dosya ve hata enjeksiyonu

- Truncated header/body, yanlış magic, yanlış checksum, bilinmeyen sürüm, duplicate ID, bozuk payload, taşmış uzunluk ve desteklenmeyen type reddedilir.
- Dosya yazma, flush ve atomik replace hataları enjekte edilir; önceki save sağlam kalır.
- Decode/validation/restore aşamasında hata, aktif WorldInstance'ı değiştirmez.
- Bilinmeyen zorunlu event/action/provider definition güvenli hata üretir.
- Sayaç ve tick sınır değerleri taşma testlerinden geçer.

### Platform ve regresyon

- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release zorunlu CI.
- Gerçek sleep veya sistem saati kullanan zaman testleri yok; kontrollü tick ve fake clock kullanılır.
- Aşama 1–7 testleri korunur; test silerek/devre dışı bırakarak CI geçirme yasaktır.
- En az bir gerçek dosya fixture'ı her desteklenen format/migration sürümü için round-trip ve compatibility testinde kullanılır.

## 12. Teslim edilecek dosyalar

- `docs/architecture/stage-8-save-load-plan.md` — bu plan.
- `docs/architecture/stage-8-save-load-design.md` — uygulama öncesi teknik tasarım ve format/migration/transaction kararları.
- `docs/architecture/stage-8-save-load-acceptance.md` — gerçek uygulama, test, CI, migration ve açık sınırlar kabul kaydı.
- `include/eldoria/persistence/` ve `src/persistence/` altında persistence API/uygulaması (nihai dizin yapısı teknik tasarımda gerekçelendirilir).
- `tests/persistence/` altında Catch2 testleri ve sürümlü fixture dosyaları.
- Gerekirse mevcut simulation header/API'lerinde sınırlı snapshot/restore erişim noktaları.

## 13. Dal, çalışma ve kapanış disiplini

- Yalnızca `feature/world-time-core` dalında çalışılır.
- Başka dala geçilmez; yeni dal oluşturulmaz; merge, rebase, cherry-pick ve force push yapılmaz.
- `main` dalına hiçbir commit veya dosya yazılmaz.
- Başlangıçta aktif dal, uzak HEAD, çalışma ağacı ve CI tabanı doğrulanır. Aktif dal doğru değilse dal değiştirilmeden durulur.
- Uzak dal ilerideyse güncel HEAD korunur; eski commit'e reset yapılmaz.
- Önceki aşamaların dosya/test/commit geçmişi silinmez veya geri alınmaz.
- Aşama tek bütünlüklü geliştirme çalışması olarak yürütülür; alt aşamalara bölünmez.
- Context7 güncel C++20, CMake, Catch2, dosya sistemi ve platform API sözleşmelerini doğrular.
- GitHub depo incelemesi, uygulama, test, belge ve CI işlerini yürütür.
- Superpowers/bağımsız reviewer erişilebiliyorsa ayrı denetim yapar; erişilemiyorsa yapılmış gibi raporlanmaz.
- Aşama teknik olarak tamamlandığında kabul raporu hazırlanır; kullanıcı onayı olmadan resmen kapatılmaz.
- Aşama 9 veya başka bir sonraki aşamaya kullanıcı onayı olmadan başlanmaz.

## 14. Başarı tanımı

Aşama 8; mevcut zaman çekirdeğinin kayıtlı durumunu güvenli sınırda, sürümlü ve deterministik biçimde kaydedip yükleyebildiğinde; bozuk/uyumsuz dosyaları aktif oturumu bozmadan reddettiğinde; migration ve atomik dosya yayımlama davranışı test edildiğinde; Aşama 1–7 regresyonları ile dört platform CI'sı başarılı olduğunda teknik olarak tamamlanmış sayılır. Resmî kapanış ayrıca kullanıcı onayı gerektirir.

---

# 13. Kaynak belge: `docs/architecture/stage-8-save-load-design.md`

# Aşama 8 — Kayıt/Yükleme Entegrasyonu Teknik Tasarımı

- Durum: Uygulama öncesi tasarım kararı
- Tarih: 2026-12-01
- Dal: `feature/world-time-core`
- Temel plan: [Aşama 8 geliştirme planı](world-time-core-complete.md#12-kaynak-belge-docsarchitecturestage-8-save-load-planmd)
- İlgili kararlar: ADR-0005 ve ADR-0006

## 1. Gerçek API incelemesinden çıkan sınırlar

Bu tasarım, mevcut Aşama 1–7 API'lerini temel alır:

- `WorldInstance` kendi `WorldClock`, `WorldCalendarEpoch` ve `WorldCalendar` nesnelerinin sahibidir. `WorldDefinition` bugün yalnızca `WorldCalendarDefinition` taşır; ayrı bir world ID, world seed veya instance ID API'si yoktur.
- `WorldCalendarDefinition` kararlı `id` ve `version` taşır. Aşama 8'in dünya tanım referansı bu ikili ve epoch değeridir. API'de bulunmayan seed/algoritma kimliği üretilmez.
- `SimulationRuntime` pending whole ticks, fractional tick numerator, pause ve fail-stop durumunu taşır. Monotonic clock pointer'ı ve son örnek platforma/oturuma bağlıdır; bunlar kaydedilmez.
- `SimulationScheduler` pending/claimed/completed durumlarını, EventId ve stable sequence sayaçlarını, aktif tick/phase ve son commit bilgisini taşır. `ScheduledEventPipeline` tick checkpoint'i varken kayıt alınamaz.
- `ActionSystem` actor kayıtları, kanal kapasitesi, action instance'ları, komut kuyruğu, terminal outbox ve sayaçları taşır. Tick checkpoint/prepared state kaydedilemez. Definition içindeki `std::function` callback'ler kaydedilmez.
- `DeterministicRng` tek akışın state/increment bilgisini verebilir; depoda merkezi RNG stream owner/registry yoktur. Bu aşama RNG akışlarını kendiliğinden keşfetmeyecek; açıkça kaydedilen participant'lar kararlı stream ID ve RNG state sunacaktır.
- `TimeSkipController::execute` senkrondur; devam token'ı veya yield noktası sunmaz. Aynı thread'de çağrı sürerken dışarıdan güvenli save noktası yoktur. Save yalnızca çağrı öncesi/sonrası dış-tick sınırında alınabilir.

## 2. Container ve canonical binary format

Yeni üçüncü taraf serialization bağımlılığı eklenmez. Save container sürüm 1, açık little-endian alan kodlamasıyla canonical binary olacaktır.

Sabit header:
1. 8 byte magic: `ELDSAVE\0`.
2. uint32 format version (1).
3. producer application version (CMake project version, currently `0.1.0`). This is diagnostic metadata; compatibility is governed by schema and protocol versions.
4. uint64 payload byte length.
5. uint64 FNV-1a-64 checksum (yalnızca kazara bozulma tespiti; kriptografik güvenlik değildir).

Payload, sabit alan sırasıyla encode edilir. Integer genişlikleri sabittir; signed integer'lar iki'nin tümleyeni temsiliyle little-endian yazılır. String'ler uint32 byte uzunluğu + UTF-8 byte dizisidir. Byte payload'ları uint32 uzunluk + ham byte dizisidir. C++ object memory, struct padding, pointer, locale veya unordered iteration serialize edilmez.

Decode sınırları:
- Maksimum toplam save boyutu: 64 MiB.
- Maksimum tek string: 1 MiB.
- Maksimum tek opaque payload: 16 MiB.
- Maksimum event/action/provider/RNG kayıt adedi: kategori başına 100.000.
- Her count/length, allocation öncesinde kalan input ve üst sınırla karşılaştırılır.
- UTF-8 alanlar doğrulanır; kararlı kimlik alanları ASCII identifier sözleşmesini izler.
- Fazladan trailing byte, eksik alan, checksum mismatch, duplicate ID/order key ve geçersiz enum değeri reddedilir.

FNV-1a-64, yalnızca bütünlük/bozulma tespiti içindir; saldırgan save dosyasına karşı doğrulama veya anti-cheat sağlamaz.

## 3. SaveGame veri sözleşmesi

Üst seviye SaveGame şu alanları taşır:
- container format version, save schema version ve simulation protocol version;
- calendar definition ID/version;
- tüm `WorldCalendarEpoch` alanları ve authoritative WorldTick;
- Runtime continuation state;
- Scheduler continuation state;
- ActionSystem continuation state;
- kararlı kimlikli RNG stream kayıtları;
- kararlı ID + schema version + byte payload içeren extension participant kayıtları.

WorldDefinition doğrulaması, yükleme sırasında verilen immutable definition'ın calendar ID/version değerini save referansıyla karşılaştırır. Eksik world identity/seed API'si nedeniyle save bu aşamada world seed veya procedural generation parametresi iddiasında bulunmaz.

## 4. Runtime restore

Runtime snapshot:
- pending whole ticks;
- fractional tick numerator (0..999,999,999);
- paused;
- faulted ve fault message.

Monotonic clock pointer, son örnek ve baseline kaydedilmez. Restore sonrasında monotonic clock varsa ilk örnek yeni baseline olur; önceki süreç/uygulama kapalı kalma süresi simülasyona eklenmez.

Faulted snapshot reddedilmek yerine faulted olarak restore edilir; hata metni korunur. Runtime'ın faulted durumunu temizleyen genel bir persistence API'si bulunmaz. Böylece kayıt/yükleme fail-stop durumunu sessizce onaramaz. Pending tick ve fractional carry, WorldTick ve nanosecond aritmetik sınırlarıyla doğrulanır.

## 5. WorldInstance restore ve sahiplik

Yeni bir restore factory, doğrulanmış calendar definition + epoch + current tick'ten yeni WorldInstance üretir. Saatin doğrudan mutasyonu genel gameplay API'si olarak açılmaz; restore erişimi sınırlı factory/friend sınırında kalır.

Yükleme canlı WorldInstance'a alan alan yazmaz. Önce ayrı staging WorldInstance ve bütün sistem snapshot'ları oluşturulur. Restore tamamlanmış nesne kümesi tek bir sahiplik nesnesi olarak çağırana verilir; uygulama oturumu bu sahipliği tek swap/replace işlemiyle kabul edebilir. Staging başarısız olursa eski oturum nesnesine dokunulmaz.

## 6. Scheduler snapshot

Scheduler snapshot yalnızca `outside_tick` fazında ve claimed event bulunmadığında üretilebilir. Kaydedilenler:
- canonical sıralı Pending EventRecord listesi;
- EventId, scheduled tick, priority, stable sequence, event type;
- payload schema version + bytes;
- next EventId ve exhausted flag;
- next stable sequence ve exhausted flag;
- son committed tick + has-committed bilgisi.

Yalnızca pending event'ler kalıcıdır; completed kayıtlar runtime geçmişidir ve scheduler semantiği için gerekli değildir. Claimed event, aktif phase, aktif tick ve checkpoint restore edilmez. Restore, her event'in tick ilişkisini, ID/sequence benzersizliğini, sayaçların mevcut kayıtlardan ileri olmasını ve handler registry type/schema desteğini doğrular. Handler callback pointer'ı kaydedilmez.

## 7. ActionSystem snapshot ve definition registry

ActionSystem snapshot yalnızca `prepared_ == false` ve tick checkpoint yokken alınır. Snapshot şunları içerir:
- aktif ve retired ActorId kayıtları;
- actor/channel kapasite kayıtları;
- ActionInstance kimliği, actor, definition ID/version, payload schema/bytes, lifecycle, start/target/last-processed tick, progress ve terminal reason;
- pending cancel/interrupt komutları ve monoton command sequence;
- tüketilmemiş terminal outbox kayıtları;
- ActionId/command sequence sayaçları ve exhausted flag'leri.

ActionDefinition callback veya closure'ları kaydedilmez. Restore, (definition ID, definition version) anahtarını immutable registry'de çözer. Sabit süreli ve değişken süreli tanımlar aynı registry sözleşmesini kullanır; variable callback'in varlığı yalnızca tanım çözümlemesiyle sağlanır. Bulunamayan tanım, payload schema uyuşmazlığı, bilinmeyen lifecycle, actor referans hatası, duplicate ActionId veya terminal outbox idempotency çakışması load'u reddeder.

Terminal outbox ActionId ile tekilleştirilir ve tüketilmemiş haliyle saklanır. Save sırasında outbox drain yapılmaz; restore sonrası tüketiciye aynı kayıtlar yalnızca bir kez sunulur.

## 8. RNG ve extension participant sözleşmesi

RNG stream kayıtları kararlı ASCII stream ID, algoritma version ve `DeterministicRngState{state, increment}` taşır. ID'ler canonical lexical sırada yazılır; duplicate ID reddedilir. PCG32 v1 için increment tek olmalıdır. RNG stream'lerinin sahibi olan sistem, kendi stream'lerini participant snapshot'ına açıkça ekler; global/static RNG keşfi yapılmaz.

Gelecekteki sistemler için `SnapshotParticipant` sözleşmesi:
- kararlı ASCII participant ID;
- non-zero schema version;
- yalnızca kendi sahip olduğu devam durumunu veren immutable byte snapshot;
- restore için staging nesnesi üreten doğrulama/restore fonksiyonu;
- canonical sıralama ve duplicate ID reddi.

Bu aşamada sahte Entity/NPC/Population provider'ı oluşturulmaz. Bilinmeyen zorunlu participant reddedilir. `required=false` olan bilinmeyen kayıtlar staging participant olarak etkinleştirilmez; opaque payload olarak korunur ve sonraki snapshot'a aynen taşınır. Aynı ID için bir factory daha sonra kullanılabilir hale gelirse kayıt normal schema doğrulamasından geçirilerek restore edilir.

## 9. TimeSkip güvenli sınırı

TimeSkip senkron olduğundan işlem ortasında SaveGame API'si çağrılabilecek bir kontrol noktası yoktur. Bu sürüm yalnızca:
- time-skip çağrısından önce, pending real-time ticks sıfırken ve dış-tick sınırında;
- time-skip çağrısı döndükten sonra, Runtime faulted değilse ve pipeline/scheduler dış-tick sınırındaysa
snapshot'a izin verir.

Atlama sırasında commit hatası Runtime'ı faulted bırakır; böyle bir Runtime ancak faulted olarak kaydedilebilir ve faulted olarak restore edilir. Continuation token veya yarım segment serialization desteği iddia edilmez.

## 10. Atomic file publication

Dosya yazımı hedefle aynı dizinde benzersiz temporary file'a yapılır. Bütün byte'lar yazılır; write/flush başarısı doğrulanır; dosya içeriği OS seviyesinde flush edilir; ardından platformun replace/rename primitive'iyle hedef tek işlemde değiştirilir. POSIX'te aynı filesystem üzerindeki rename ve parent directory sync; Windows'ta write-through replace semantics kullanılır. Geçici dosya hedefle aynı dizinde olduğu için cross-volume rename yapılmaz.

Hata halinde temporary file temizlenir ve eski hedef dosyaya dokunulmaz. Platform replace işlemi başarısızsa eski dosya korunur. Directory durability garantisi platformun sunduğu seviyede belgelenir; standart `std::filesystem::rename` tek başına tüm platformlarda replace/durability garantisi olarak varsayılmaz.

## 11. Load transaction ve migration

Load önce dosya boyutunu sınırlar, header/length/checksum doğrular, ardından tüm SaveGame'i bellekte decode eder. Definition, handler, action ve participant registry'leri staging aşamasında çözülür. Yeni WorldInstance, Runtime, Scheduler, ActionSystem ve participant state'i canlı session dışında kurulur. Bütün cross-reference ve invariant kontrolleri geçmeden staging session yayımlanmaz.

İlk desteklenen schema sürümü 1'dir. Aynı sürüm doğrudan decode edilir. Henüz daha eski bir released format olmadığı için v1 öncesi migration yoktur; desteklenmeyen eski/gelecek sürümler açık uyumluluk hatası verir. Migration altyapısı sürüm adımları için ayrı registry biçiminde tasarlanır; v1'den sonraki migration gerçek eski fixture eklenmeden desteklenmiş sayılmaz. Decode/load kaynak dosyayı değiştirmez.

## 12. Structured persistence errors

Throwing APIs remain available for internal composition. Non-throwing entry points (`try_read_file`, `try_write_atomic`, `WorldSessionSlot::try_save`, `WorldSessionSlot::try_load`) return `PersistenceStatus` with stable `PersistenceErrorCode` values: `io_failure`, `invalid_save`, `unsupported_version`, `incompatible_content`, `unsafe_boundary`, and `restore_failure`. This keeps UI/application error handling independent of free-form exception text.

## 13. Test stratejisi ve bilinen uygulama kapıları

Catch2 v3 testleri gerçek fixture dosyalarıyla format header, checksum, truncation, length limits, future version, duplicate identity, scheduler pending event, ActionSystem lifecycle/command/outbox, RNG continuation, Runtime carry/fault/pause, staging rollback ve atomic replace hata enjeksiyonunu kapsar.

Aşama 1–7 mevcut testleri korunur. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release zorunludur. Yerel platformda doğrulanamayan bir özellik yalnızca CI başarılarıyla raporlanır; dört işin tamamı yeşil olmadan teknik kabul verilmez.

Bağımsız reviewer/Superpowers erişimi yoksa bu açıkça belirtilir. Context7 dokümantasyon doğrulaması, bağımsız kod incelemesi yerine geçmez.

---

# 14. Kaynak belge: `docs/architecture/stage-8-save-load-acceptance.md`

# Aşama 8 — Kayıt/Yükleme Kabul ve Doğrulama Kaydı

- Durum: **KAPATILDI — 2026-12-02 (kullanıcı onayı)**
- Dal: `feature/world-time-core`
- Kapsam: Aşama 8 — Save/Load Integration
- Teknik tasarım: [stage-8-save-load-design.md](world-time-core-complete.md#13-kaynak-belge-docsarchitecturestage-8-save-load-designmd)
- Korunan başlangıç planı: [stage-8-save-load-plan.md](world-time-core-complete.md#12-kaynak-belge-docsarchitecturestage-8-save-load-planmd)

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
