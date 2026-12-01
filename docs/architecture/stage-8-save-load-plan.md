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
