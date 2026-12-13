# GY-09 — Hibrit Simülasyon Altyapısı: Bağlayıcı Teknik Sözleşme

- Aşama: GY-09
- Sözleşme sürümü: 1.1
- Durum: Denetim bulgularıyla revize edildi (v1.1); uygulama öncesi mimari kapılar bağlayıcıdır
- Mimari belge dalı: `docs/foundation`
- Dil ve araç zinciri: C++20, mevcut CMake, Catch2/CTest ve mevcut CI matrisi
- Ön koşullar: GY-02B dünya zamanı, GY-03 bölgesel adresleme, GY-04 Generation, GY-05 makro coğrafya, GY-06 iklim/biyomlar ve GY-07 ekoloji altyapısı tamamlanmış olmalıdır. GY-08'in mevcut kapsamı idari olarak kapatılmıştır; açık kalite/performance kapıları GY-09 boyunca ayrı kanıt ve karar kaydıyla ele alınır.
- Bağlayıcı mimari karar: [ADR-0002 — Hibrit Dünya Simülasyonu](../decisions/ADR-0002-hybrid-world-simulation.md)
- İlgili kanonik sözleşmeler: [Dünya Zamanı Çekirdeği](world-time-core-complete.md), [Bölgesel Dünya Adresleme](regional-world-addressing.md), [GY-07 Ekoloji](stage-7-ecology-living-systems-contract.md), [GY-08 Kaynaklar](stage-8-natural-resources-cycles-contract.md)

Bu belge GY-09'un mimari ve teknik davranış sözleşmesidir. Uygulama planı veya tamamlanma raporu değildir. Buradaki kararlar uygulama dalında örtük biçimde değiştirilemez; sapma gerekiyorsa önce mimari dalda gerekçeli karar kaydı ve sözleşme güncellemesi yapılır.

## 1. Amaç ve değişmez tasarım ilkeleri

GY-09, büyük dünya simülasyonunda oyuncudan ve yüksek ayrıntı gerektiren etkileşimlerden uzaktaki bölgelerin maliyetini yönetirken yaşayan dünyanın sürekliliğini korur. Sistem, bölgelerin ne zaman tam olarak yürütüleceğini, ne zaman daha düşük maliyetli bir temsil/hesaplama politikası kullanacağını, ne zaman yeniden etkinleştirileceğini ve arada geçen dünya zamanının nasıl telafi edileceğini tanımlar.

Bağlayıcı ilkeler:

1. **Tek otorite:** Her dünya ve bölge için tek bir authoritative mutable simülasyon durumu vardır. LOD seviyeleri bağımsız dünya kopyaları veya birbirinden ayrı stok/nüfus otoriteleri değildir.
2. **Zamandan bağımsızlık:** Simülasyon WorldClock/SimulationRuntime tarafından yürütülür; render FPS, kamera çizimi veya grafik thread'i dünya zamanını ilerletemez.
3. **Durum koruma:** Etkinleştirme, uzaklaştırma ve LOD değişimi authoritative durumu kaybettiremez, çoğaltamaz veya sessizce sıfırlayamaz.
4. **Olay koruma:** Düşük ayrıntı, önemli olayları yok sayma veya olay geçmişini silme izni vermez.
5. **Deterministik sıra:** Aynı kayıtlı başlangıç durumu, aynı dünya zamanı, aynı sürümlü kurallar ve aynı girdiler aynı sonuçları üretmelidir.
6. **Önce doğruluk:** İlk uygulama tek iş parçacıklı ve sıralıdır. Paralel yürütme, ölçüm ve ayrı tasarım kararı olmadan bu sözleşmenin parçası değildir.
7. **Mevcut altyapıyı kullan:** Yeni WorldClock, scheduler, takvim, RNG çekirdeği, coğrafya adresleme veya genel persistence sistemi oluşturulmaz.
8. **Ölçülebilir maliyet:** LOD/uzak simülasyonun faydası benchmark, bellek ve catch-up ölçümleriyle gösterilir; yalnızca daha az kod çalıştırdığı varsayımıyla kabul edilmez.

## 2. Kapsam

GY-09 aşağıdaki altyapıyı tanımlar ve uygular:

- Bölgesel simülasyon yaşam döngüsü ve etkin/uzak durum yönetimi.
- Yüksek, orta ve düşük simülasyon ayrıntı politikaları.
- Bölge bazında son başarılı simülasyon zamanı ve ilerleme bilgisinin tutulması.
- Uzak bölgelerde güvenli, deterministik ve sistem bazlı özet ilerleme.
- Yeniden etkinleştirme ve catch-up yürütümü.
- Önemli olayların kayıt, sıralama, saklama, teslim ve tekrar işlenmeme kuralları.
- LOD geçişlerinde authoritative durum ve invariant koruması.
- Mevcut GY-05 coğrafya, GY-06 iklim, GY-07 ekoloji ve GY-08 kaynak sistemleriyle entegrasyon sınırları.
- Mevcut SaveGame/SnapshotParticipant altyapısında bölgesel devamlılık verilerinin saklanması.
- Determinizm, test, performans ve bellek kabul ölçütleri.

## 3. Kapsam dışı

GY-09 aşağıdakileri uygulamaz:

- Renderer, kamera, çizim mesafesi, görsel LOD, chunk mesh üretimi veya grafik thread yönetimi.
- UI, debug paneli veya kullanıcıya dönük bölge yönetim arayüzü.
- Yeni WorldClock, WorldCalendar, SimulationRuntime, SimulationScheduler veya time-skip sistemi.
- Yeni coğrafi hiyerarşi, dünya adresleme, chunk streaming veya fiziksel dünya projeksiyonu.
- Bireysel NPC/actor AI, pathfinding, görev, savaş, animasyon veya bireysel hayvan simülasyonu.
- Yerleşim ekonomisi, fiyat, ticaret, üretim zinciri, nüfus ihtiyaçları veya GY-10 kapsamındaki toplum sistemleri.
- GY-08'de etkin olmayan 14 biyolojik kaynak türünü etkinleştirme veya yeni hasat/yield sağlayıcısı oluşturma.
- Fiziksel meteoroloji, hidrodinamik veya ayrıntılı hava durumu.
- Paralel simülasyon, dağıtık simülasyon, ağ/multiplayer senkronizasyonu.
- Mevcut çalışan modüllerin gerekçesiz yeniden yazımı veya yeni persistence formatı.

## 4. Bölge kimliği ve simülasyon sahipliği

### 4.1 Mevcut coğrafi hiyerarşi

GY-03'ün mevcut hiyerarşisi korunur:

`World → Continent → GeographicRegion → LocalArea → Chunk`

GY-09 yeni bir coğrafi kimlik türü veya ikinci adresleme sistemi oluşturmaz.

**GY-09'un ilk sürümdeki simülasyon yaşam döngüsü birimi `LocalArea`'dır.** Her LocalArea tek bir bölgesel simülasyon kaydına karşılık gelir. Bunun gerekçesi, LocalArea'nın mevcut sözleşmede Chunk'ların doğrudan sahibi olması ve simülasyon yaşam döngüsünü render/Chunk ayrıntısından ayırmaya elverişli sabit bir coğrafi sahiplik sınırı sunmasıdır.

- `GeographicRegion` ve `Continent`, yönetim, öncelik gruplama ve toplu raporlama için üst düzey gruplardır; ilk sürümde kendi başlarına ikinci bir authoritative simülasyon durumu taşımazlar.
- `Chunk`, adresleme/streaming/görsel altyapı birimidir; tek başına GY-09 simülasyon yaşam döngüsü birimi değildir.
- Bir LocalArea'nın authoritative kayıtları tek bir LocalArea kimliğiyle ilişkilendirilir. Child Chunk sayısı veya render durumu bu sahipliği değiştirmez.
- Coğrafi sınırda komşuluk ve dünya dışı adres davranışı GY-03/ADR-0007/ADR-0008 kurallarına tabidir; wraparound veya örtük komşu üretimi yoktur.

Uygulama öncesi kod denetiminde mevcut GY-03 kayıtlarının LocalArea kimliğini GY-05 makro örnek adresleriyle bağlamak için gereken kararlı eşleme bulunamazsa, yeni adresleme icat edilmez. Eşleme ihtiyacı açık bir adapter/association olarak belgelenir ve sahiplik GY-03'ün mevcut kimliklerine dayanır.

### 4.2 Authoritative durum

Her LocalArea için tek bir authoritative durum ve tek bir devamlılık kaydı bulunur. Kavramsal kayıt en az şunları içerir:

- LocalAreaId ve WorldId,
- simülasyon yaşam döngüsü durumu,
- geçerli simülasyon ayrıntı politikası,
- son tamamen commit edilmiş WorldTick ve takvim günü,
- son uygulanan mevsim/season boundary bilgisi veya eşdeğer sürümlü ilerleme işareti,
- bekleyen ve işlenmiş önemli olaylara ait referanslar/sequence bilgisi,
- sistem bazlı catch-up continuation bilgisi,
- schema/rule version ve bütünlük doğrulama bilgisi.

Bu alanlar mantıksal sözleşmedir; C++ tip adları ve fiziksel yerleşim mevcut kod tabanının StrongId, Result ve persistence düzeniyle uyumlandırılabilir.

Bölgesel kayıt, GY-07 EcologyState veya GY-08 ResourceStock gibi sistemlerin authoritative verilerinin yerine geçmez. Yalnızca yürütme politikası, zaman ilerlemesi ve olay/catch-up devamlılığını yönetir.

## 5. Simülasyon ayrıntı seviyeleri

LOD seviyeleri görsel kaliteyi değil, simülasyon sistemlerinin yürütme politikasını tanımlar. İlk sürümde üç seviye kullanılır:

| Seviye | Ad | Amaç | Zorunlu davranış |
|---|---|---|---|
| LOD-H | Yüksek / etkin | Yakın etkileşim veya yüksek doğruluk gerektiren bölge | Kayıtlı sistemleri mevcut normal zaman çözünürlüğü ve pipeline sırasıyla yürütür. |
| LOD-M | Orta / bölgesel | Etkin oyuncu alanının dışındaki, ancak daha sık takip edilmesi gereken bölge | Yalnızca sistem sözleşmesinde açıkça tanımlanmış, deterministik ve doğrulanmış toplulaştırma/seyrekleştirme kullanabilir. |
| LOD-L | Düşük / uzak | Uzun süre etkileşim almayan uzak bölge | Olayları ve continuation bilgisini korur; sistem bazında onaylanmış özet ilerleme veya güvenli ertelenmiş catch-up uygular. |

### 5.1 Seviyelerin bağlayıcı anlamı

- LOD-H, sistemin kendi teknik sözleşmesinde tanımlanan normal yürütme davranışıdır; 60 Hz tick kullanan her sistemin her tick'te çalışması gerektiği anlamına gelmez. GY-07 ve GY-08 gibi günlük sistemler kendi günlük/mevsimsel cadence'lerini korur.
- LOD-M ve LOD-L, sistemlerin güncellemesini keyfî biçimde atlama izni değildir. Her sistem için desteklenen LOD davranışı bir adapter/policy ile açıkça kaydedilmelidir.
- Bir sistem için doğrulanmış LOD-M/LOD-L modeli yoksa o sistemin authoritative değişimleri normal kurallarıyla sırayla işlenir veya bölge ilgili ayrıntı düzeyinde tutulur. Sessiz veri dondurma, uydurma katsayı veya kayıplı toplulaştırma yasaktır.
- LOD seviyeleri arasında geçiş, aynı authoritative durum üzerinde yürütme politikasını değiştirir; durumun başka bir LOD kopyasına aktarılması değildir.
- LOD-H/M/L eşikleri ilk sözleşmede sabit metre, chunk sayısı, saniye veya kamera uzaklığı olarak tanımlanmaz. Bunlar aktivasyon politikasının sürümlü parametreleridir ve yalnızca ölçüm/testle seçilir.

### 5.2 Sistem yetenek bildirimi

Her GY-09'a kayıtlı simülasyon sistemi, desteklediği uzak yürütme yeteneğini açıkça bildirir:

- `ExactSequential`: Normal sistem adımlarını aynı sırayla ve eksiksiz yürütür.
- `ExactBatched`: Normal adımlarla canonical sonuç eşdeğerliği kanıtlanmış toplu hesap yürütür.
- `BoundedApproximation`: Sürümü, hata sınırı, koruduğu invariant'lar ve yeniden etkinleştirme düzeltme kuralı açıkça belgelenmiş yaklaşık hesap yürütür.
- `DeferredExactCatchUp`: Uzakken authoritative sistem adımını çalıştırmaz; gerekli girdileri ve zamanı kayıpsız saklar, yeniden etkinleşmede adımları sıralı ve eksiksiz uygular.

Bu yetenekler sistem bazındadır; bölgeye global bir “her şey yaklaşık” anahtarı uygulanamaz. İlk sürümde varsayılan yetenek `ExactSequential` veya `DeferredExactCatchUp`'tır. `ExactBatched` ve `BoundedApproximation` ancak ayrı test/benchmark ve açık hata/invariant sözleşmesiyle etkinleştirilebilir.

## 6. Bölge yaşam döngüsü ve aktivasyon

### 6.1 Yaşam döngüsü durumları

İlk sürümde bölgesel yaşam döngüsü aşağıdaki mantıksal durumları kullanır:

- **Active:** Bölge LOD-H veya LOD-M yürütümünde; normal sistem kayıtları uygulanır.
- **Remote:** Bölge LOD-L politikasında; sistemlerin uzak yürütme yetenekleri uygulanır, olaylar ve ilerleme kaydı korunur.
- **CatchingUp:** Bölge yeniden etkinleştirilmiş, ancak son commit edilmiş dünya zamanı güncel zamandan geride; eksik aralık deterministik biçimde işlenmektedir.

Hata/bozuk kayıt durumu bu üç durumdan biri gibi ele alınmaz. Catch-up veya doğrulama başarısız olursa bölge kısmi ilerlemeyle Active olarak yayımlanamaz; hata/diagnostic üretilir ve son başarılı commit geri korunur.

### 6.2 Aktivasyon girdileri

Aktivasyon kararı yalnızca kamera/render uzaklığına bağlanamaz. Politika en az şu sinyalleri değerlendirebilir:

1. Oyuncu veya aktif oturumun bölgeyle etkileşim/proximity ilişkisi.
2. Bekleyen önemli olay veya yakın zamanda işlenmesi zorunlu olay.
3. Başka bir etkin sistemin açık bağımlılık talebi.
4. Sistem tarafından bildirilen doğruluk/etkileşim gereksinimi.
5. Catch-up backlog ve güvenli işleme kapasitesi.
6. Açıkça sürümlenmiş oyun kuralı veya test/administrative override.

Aktivasyon değerlendirmesi deterministik olmalıdır. Aynı snapshot ve aynı policy version aynı LOD kararını üretmelidir.

### 6.3 Öncelik ve çakışma

Birden fazla bölge aynı anda etkinleşmek istediğinde öncelik sırası deterministik olmalıdır. İlk sürümde sıralama anahtarı:

1. Kritik olarak sınıflandırılmış ve işlenmesi gereken olay,
2. oyuncu/oturum doğrudan etkileşim talebi,
3. sistem bağımlılığı veya zorunlu doğruluk talebi,
4. daha eski son başarılı simülasyon zamanı,
5. kararlı WorldId ve LocalAreaId sırası.

Aynı öncelik sınıfındaki bölgeler kararlı kimlik sırasıyla tie-break edilir. Duvar saati, thread scheduling veya unordered container iterasyonu karar sırasını etkileyemez.

### 6.4 Deaktivasyon

Bir bölge Remote durumuna geçirilmeden önce:

- o ana kadar başlamış transaction tamamlanmalı veya tamamen geri alınmalı,
- son commit edilmiş WorldTick ve takvim günü kaydedilmeli,
- bekleyen önemli olaylar ve sistem continuation verileri korunmalı,
- authoritative sistem snapshot/hash ve gerekli schema/rule version bilgisi doğrulanmalı,
- kayıt/persistence gereksinimi varsa mevcut SaveGame katılımcılarına tutarlı snapshot sunulmalıdır.

Deaktivasyon, bölgenin nüfusunu, kaynak stoklarını, ekoloji kayıtlarını veya olay geçmişini temizleyemez.

## 7. Catch-up ve zaman ilerlemesi

### 7.1 Tek zaman otoritesi

- WorldClock tek dünya zamanı otoritesidir; yalnızca mevcut SimulationRuntime ilerletir.
- Bölgesel simülasyon yöneticisi WorldClock'u ilerletemez veya yeni saat oluşturamaz.
- Catch-up hedef zamanı, SimulationRuntime'ın işlenmekte olduğu tutarlı WorldTick snapshot'ından alınır.
- WorldCalendar gün/mevsim sınırlarını mevcut takvim sözleşmesine göre sağlar.
- Pause sırasında dünya simülasyonu ve catch-up ilerlemez. Uygulama kapalı kaldı diye dünya zamanı kendiliğinden ilerlemez.
- Catch-up, time-skip ile aynı deterministik günlük/mevsimsel sistem kurallarını kullanır; ikinci bir zaman atlama mekanizması değildir.

### 7.2 Catch-up yürütme sırası

Catch-up şu sırayı izler:

1. Bölgenin kimliği, son commit zamanı, schema ve rule version doğrulanır.
2. Hedef WorldTick snapshot'ı sabitlenir.
3. Bekleyen önemli olaylar ve sistem continuation kayıtları canonical sıraya alınır.
4. Her sistem kendi ilan ettiği yeteneğe göre eksik aralığı işler.
5. ExactSequential/DeferredExactCatchUp sistemleri normal sistem cadence'ini ve pipeline sırasını atlamadan yürütür.
6. ExactBatched sistemler yalnızca eşdeğerlik kanıtı bulunan aralıkları toplu işler.
7. BoundedApproximation sistemleri yalnızca kayıtlı sürüm ve hata sınırı içinde çalışır; korunan invariant'ları her commit'te doğrular.
8. Olay teslimleri, idempotency ve işlenmiş sequence bilgisi güncellenir.
9. Bölgesel ve sistem invariant'ları doğrulanır.
10. Tüm bölgesel geçiş tek commit sınırında yayımlanır ve bölge Active durumuna alınır.

Catch-up adımları büyükse deterministik bütçelerle parçalara ayrılabilir. Parçalama, aynı hedef WorldTick ve aynı girdiler için sonuç sırasını değiştiremez. Her parça continuation state'i kaydeder; yarıda kesilme veya yeniden başlatma aynı adımın iki kez commit edilmesine neden olamaz.

### 7.3 Günlük ve mevsimsel sistemler

GY-07 ekolojisi ve GY-08 doğal kaynakları günlük/mevsimsel kurallara sahiptir. Bu nedenle:

- Günlük veya mevsimsel sınırların atlanması, ilgili sistemin kendi sözleşmesi açıkça izin vermedikçe yasaktır.
- GY-07 günlük büyüme/tüketim/üreme/ölüm/yayılım ve mevsimsel habitat yeniden değerlendirmesi normal sırada korunur.
- GY-08 günlük stok/ledger/doğal döngü geçişleri normal sırada korunur; 14 etkin olmayan biyolojik tür LOD nedeniyle etkinleştirilemez.
- Bu sistemler için ilk varsayılan uzak davranış `ExactSequential` veya `DeferredExactCatchUp`'tır. Daha ucuz toplu hesap ancak normal günlük pipeline ile canonical state parity ve invariant testleri kanıtlandığında kabul edilir.
- Birden fazla sistem aynı gün sınırında çalışıyorsa mevcut SimulationPipeline faz ve sistem sırası korunur; GY-09 yeni bir alternatif sıra tanımlamaz.

### 7.4 Catch-up sınırları ve hata

Catch-up hedef zamanı, güncel WorldTick'i aşamaz. Negatif aralık, geriye giden bölgesel zaman, takvim uyuşmazlığı, sürüm uyuşmazlığı veya taşma açık hata üretir.

Catch-up başarısız olursa:
- son başarılı authoritative durum korunur,
- kısmi sistem state'i yayımlanmaz,
- işlenmiş olaylar geri alınır veya idempotent continuation ile güvenli biçimde tekrar oynatılabilir,
- hata bölge kimliği, sistem kimliği, zaman aralığı ve hata koduyla raporlanır.

## 8. Önemli olaylar ve olay devamlılığı

### 8.1 Olay kaydı

LOD-L veya Remote durumunda önemli olaylar kaybolamaz. Olay kaydı en az şu mantıksal alanları taşır:

- kararlı EventId,
- WorldId ve LocalAreaId,
- oluşma WorldTick'i ve varsa WorldCalendar günü,
- olay türü ve üreten sistem kimliği,
- sistem/olay schema version,
- önem/işleme sınıfı,
- deterministic sequence/tie-break anahtarı,
- canonical payload veya güvenli payload referansı,
- pending/processed durumu ve işleme sonucu referansı.

Payload pointer, bellek adresi veya unordered container düzenine bağlı olamaz. Kalıcı saklama gerekiyorsa mevcut persistence formatının sürümlü katılımcısı kullanılır.

### 8.2 Olay sınıfları

Her olay üreten sistem olaylarını açıkça sınıflandırır:

- **Critical:** Mevcut time-skip/SimulationRuntime sözleşmesinde kritik işlem gerektiren ve gecikmesi dünya kurallarını bozabilecek olay.
- **Important:** Oyuncu uzakta olsa bile sonucu, bildirimi veya etkisi korunması gereken olay.
- **Routine:** Sonucu sistemin kendi deterministik state transition'ında temsil edilen, ayrı bir olay kaydı olarak saklanması gerekmeyen rutin değişim.

Olayın Critical olması, GY-09'un kendiliğinden WorldClock'u kesebileceği anlamına gelmez. Time-skip interruption yalnızca mevcut kritik olay sözleşmesinin izin verdiği yoldan yapılır. Important olaylar geciktirilebilir ancak silinemez veya ikinci kez uygulanamaz.

### 8.3 Sıralama ve idempotency

Bekleyen olaylar en az şu canonical sırayla işlenir:

1. WorldTick,
2. tanımlı olay önem sırası,
3. producer system stable ID,
4. deterministic sequence,
5. EventId.

EventId ve işlenmiş sequence kaydı, tekrar yükleme/catch-up durumunda olayın ikinci kez uygulanmasını önler. Olay tüketimi ve ilgili state transition aynı transaction/commit sınırında olmalıdır.

### 8.4 Saklama ve arşivleme

- Pending Important/Critical olaylar işlenmeden silinemez.
- Processed olayların ne zaman özetleneceği/silineceği, olay türünün persistence/retention kuralında açıkça tanımlanmalıdır.
- İlk sürümde otomatik zaman bazlı silme veya sınırsız olay geçmişi zorunlu değildir; ancak pending olaylar için sınırsız büyüme riski ölçülmeli ve backpressure/diagnostic davranışı tanımlanmalıdır.
- Olay kapasitesi dolduğunda önemli olayları sessizce düşürmek yasaktır. Üretici işlem başarısız olmalı, backpressure uygulamalı veya sözleşmede tanımlı kalıcı depolama yoluna geçmelidir.
- Routine olaylar, sistemin authoritative state transition'ında zaten temsil ediliyorsa gereksiz event-log kopyası oluşturmaz.

## 9. GY-05–GY-08 sistem entegrasyon sözleşmesi

### 9.1 GY-05 MacroGeography

- MacroGeography coğrafi özelliklerin authoritative kaynağıdır.
- GY-09 coğrafya, komşuluk, dünya sınırı veya makro örnek adresini yeniden üretmez.
- Bölgesel LocalArea ↔ makro örnek eşlemesi kararlı ve doğrulanabilir olmalıdır.
- Uzak simülasyon coğrafi artifact'i değiştiremez.

### 9.2 GY-06 ClimateBiomes

- ClimateBiomes mevcut iklim/biyom artifact'inin authoritative girdisidir.
- GY-09 yeni iklim veya hava durumu simülasyonu oluşturmaz.
- Mevsimsel iklim girdileri mevcut WorldCalendar ve GY-06 sözleşmesiyle tüketilir.
- Uzak hesap, iklim verisini sessizce yaklaşık veya farklı sürümde yorumlayamaz.

### 9.3 GY-07 EcologyState

- EcologyState bitki toplulukları ve hayvan popülasyonları için authoritative durumdur.
- GY-09 ekolojik durumun ikinci bir kopyasını, ikinci bir nüfus/biyokütle otoritesini veya alternatif ecology persistence'ını oluşturmaz.
- İlk uzak yürütüm, GY-07'nin günlük ve mevsimsel cadence'ini korur; toplu hesap ancak canonical state parity ve popülasyon/biyokütle muhasebesi kanıtıyla kabul edilir.
- Bölge LOD geçişi topluluk/popülasyon toplamlarını, kapasiteyi, tüketimi veya hareket muhasebesini değiştiremez.

### 9.4 GY-08 NaturalResourceWorld

- ResourceStock, capacity ve ledger mevcut GY-08 sözleşmesinin authoritative durumudur.
- GY-09 stok/ledger için ikinci bir otorite oluşturmaz; uzak simülasyon yalnızca mevcut provider/pipeline arayüzlerini kullanır.
- 34 etkin biyolojik olmayan kaynak türü mevcut etkinlik ve erişilebilirlik kurallarına tabidir.
- 14 etkin olmayan biyolojik katalog türü, LOD, catch-up veya olay üretimi nedeniyle etkinleştirilemez; bunun için ayrı provider/yield/ledger entegrasyonu ve mimari onay gerekir.
- GY-08'in clang-format, clang-tidy, benchmark, 4 GiB peak RSS ve golden-hash açık kapıları GY-09 kabul raporunda ayrı bir GY-08 devir kontrol listesi olarak yeniden değerlendirilir. GY-09'un kendi testlerinin geçmesi bu açık kapıları otomatik kapatmaz; eski CI kanıtı yeni commit için yeniden kullanılamaz.

## 10. Determinizm ve hata güvenliği

- Catch-up, bölge aktivasyon kararı, olay sıralaması ve LOD geçişi aynı canonical girdilerde aynı sonucu üretmelidir.
- RNG gerekiyorsa GY-04'ün sürümlü domain-separated stream türetimi kullanılır. Her bölge/sistem/işlem için kararlı domain ve kimlik anahtarı gerekir; global RNG tüketim sırası LOD sonucunu belirleyemez.
- RNG gerektirmeyen deterministik sistemlere sırf LOD için RNG eklenmez.
- Hash ve serialization; sabit genişlikli alan, açık endian, canonical kayıt sırası kullanır. Pointer, padding, platforma bağlı bellek temsili ve unordered iteration hash'e girmez.
- Bölge ve olay kayıtları için schema/rule version açık olmalıdır. Desteklenmeyen ileri sürüm sessizce varsayılan değerle yüklenemez.
- Bir LOD geçişi veya catch-up prepare/validate/commit sınırına uymalıdır. Hata durumunda yarım bölgesel commit veya kısmi olay teslimi bırakılamaz.
- Aynı aralığın tekrar catch-up edilmesi idempotent olmalı veya zaten işlenmiş aralık açıkça reddedilmelidir.
- Sistem sırası mevcut SimulationPipeline'ın deterministik faz/sıra sözleşmesini izler.

## 11. Save/Load ve devamlılık

- Mevcut SaveGame, SnapshotParticipant ve kayıt/yükleme doğrulama altyapısı kullanılır.
- Yeni genel amaçlı persistence sistemi, ikinci save formatı veya ayrı world snapshot yöneticisi oluşturulmaz.
- Bölgesel lifecycle kaydı, son commit edilmiş zaman, LOD policy version, pending Important/Critical olaylar, event sequence/idempotency bilgisi ve catch-up continuation state'i gerekli SnapshotParticipant kapsamına girer.
- Yükleme sonrası bölge, kayıtlı son commit zamanından güncel WorldClock snapshot'ına göre catch-up gerekip gerekmediğini deterministik hesaplar.
- Save/Load round-trip; bölge kimliği, LOD durumu, son işlenen zaman, olay kuyruğu, event sequence ve authoritative GY-07/GY-08 state hash'lerinin korunmasını doğrular.
- Eski/uyumsuz schema veya eksik continuation verisi açık hata/diagnostic üretir; sessiz varsayılan değerle state kaybı kabul edilmez.
- Save sırasında CatchingUp durumundaki bölge ya tutarlı continuation snapshot'ı olarak saklanır ya da mevcut save transaction kurallarına uygun biçimde commit sınırına kadar tamamlanır. Yarım transaction kaydedilemez.

## 12. Performans, bellek ve ölçek

### 12.1 Benchmark profilleri

Mevcut dünya benchmark profilleri korunur:

- Small: 128×64
- Medium: 512×256
- Large: 2048×1024

GY-09 ölçümleri en az şu senaryoları kapsar:

- tüm bölgeler LOD-H,
- sabit bölge oranlarıyla LOD-H/LOD-M/LOD-L karışımı,
- bölge deaktivasyonu ve yeniden etkinleştirme,
- kısa, orta ve uzun catch-up aralıkları,
- önemli olay kuyruğu yoğunluğu,
- SaveGame encode/restore,
- GY-05 MacroGeography + GY-06 ClimateBiomes + GY-07 EcologyState + GY-08 ResourceWorld ile birleşik pipeline.

Her profil için aktif/uzak LocalArea sayısı ve oranı, her LOD'da sistem başına çalışma sayısı, normal tick/günlük geçiş süresi, catch-up süresi, olay kuyruğu boyutu, serialization boyutu ve tepe RSS raporlanır.

### 12.2 Bellek bütçesi

- Birleşik pipeline için 4 GiB tepe bellek sınırı korunur.
- GY-07 Large profilinde daha önce kaydedilen yaklaşık 2.82 GiB RSS baseline'ı risk göstergesidir; bu değer GY-09 başlangıcında yeniden ölçülmüş kabul edilmez.
- GY-09 bellek maliyeti, GY-07/08 artifact'lerini ve olay/continuation verilerini aynı süreçte tutan ölçümle raporlanır.
- Sadece GY-09 modülünün tek başına belleği değil, birleşik süreç peak RSS/working-set değeri esas alınır.
- Fiziksel 4 GiB hedef makine ölçümü yapılmadıysa CI/başka donanım sonucu proxy olarak etiketlenir; hedef donanım doğrulaması iddia edilmez.
- Olay kuyruğu ve catch-up continuation için kontrolsüz/sınırsız büyüme kabul edilmez. Kapasite ve backpressure davranışı ölçülür.

### 12.3 Başarı ölçütü

LOD sisteminin kabulü için yalnızca LOD-H dışındaki iş sayısının azalması yeterli değildir. Karşılaştırma aynı seed, world config, başlangıç state'i ve hedef WorldTick üzerinde yapılır. Ölçüm, doğruluk sınıfını (exact/approximate), state farklarını ve maliyet farkını birlikte raporlar. Approximation kullanılıyorsa hata sınırı ve korunan invariant'lar raporun parçasıdır.

## 13. Test ve kabul kriterleri

### 13.1 Birim ve invariant testleri

- LocalArea/World kimliği eşleşmesi ve coğrafi sahiplik doğrulaması.
- Geçersiz LOD, policy version ve sistem capability bildiriminin reddi.
- LOD-H/M/L geçişlerinde authoritative state hash ve temel invariant'ların korunması.
- Deaktivasyon sırasında pending transaction'ın commit/rollback doğruluğu.
- Aktivasyon önceliği ve tie-break sırasının deterministik olması.
- WorldTick gerilemesi, taşma, takvim uyumsuzluğu ve geçersiz catch-up aralığının reddi.
- Olay EventId benzersizliği, canonical ordering, idempotency ve pending event retention.
- Olay kuyruğu kapasitesi/backpressure davranışı.
- Catch-up parçalaması, yeniden başlatma ve tekrar yürütümünde çift commit olmaması.
- Save/Load continuation ve bozuk/uyumsuz snapshot rejection.

### 13.2 Sistem ve entegrasyon testleri

- Aynı seed/config/start state/hedef tick için tekrarlı LOD/catch-up canonical hash eşitliği.
- LOD-H normal yürütüm ile ExactBatched yürütüm canonical parity testi.
- DeferredExactCatchUp sonrası normal sıralı yürütümle canonical parity testi.
- GY-07 için günlük/mevsimsel adımların ve nüfus/biyokütle invariant'larının korunması.
- GY-08 için stok/kapasite/ledger invariant'larının korunması; etkin olmayan 14 biyolojik türün etkinleşmemesi.
- Önemli olayın uzak bölgede korunması, doğru sırada teslimi ve tekrar uygulanmaması.
- Birden fazla bölgenin farklı sırada aktive edilmesinin sonuçları değiştirmemesi.
- Save/Load öncesi ve sonrası catch-up devamlılığı.
- GY-05–GY-08 mevcut determinism, persistence ve regression testlerinde gerileme olmaması.

### 13.3 Platform ve kalite kapıları

- Ubuntu Debug ve Release.
- Windows MSYS2 UCRT64 Debug ve Release.
- CMake configure/build ve CTest.
- clang-format ve mevcut clang-tidy kalite kontrolleri.
- Small/Medium/Large benchmark sonuçları ve rapor artifact'ları.
- Birleşik pipeline peak RSS ve 4 GiB bütçe kanıtı.
- Son uygulama commit'i ile CI run/benchmark raporlarının açıkça eşleştirilmesi.

Yeni CI veya benchmark çalışması yalnızca kullanıcı talimatı ve mevcut CI durumu kontrol edilerek başlatılır. Çalışan CI varken yeni CI başlatılmaz.

### 13.4 GY-09 teknik kabulü

GY-09 ancak aşağıdakilerin tümü kanıtlandığında teknik olarak kabul edilir:

1. Tek authoritative state ve LocalArea sahipliği korunmuştur.
2. LOD geçişleri durum kaybı/çoğalması oluşturmamıştır.
3. Catch-up deterministik, idempotent ve kayıt/yükleme devamlılığına sahiptir.
4. Important/Critical olaylar kaybolmamış ve ikinci kez uygulanmamıştır.
5. GY-05–GY-08 entegrasyon invariant'ları ve regresyonları geçmiştir.
6. Dört zorunlu CI yapılandırması ve kalite kontrolleri başarılıdır.
7. Üç benchmark profili, birleşik pipeline bellek ölçümü ve LOD maliyet karşılaştırması raporlanmıştır.
8. Bilinen sınırlamalar, desteklenmeyen sistem capability'leri ve approximation hata sınırları açıkça kaydedilmiştir.
9. GY-08'den devralınan açık kalite kapıları ayrı ayrı yeniden değerlendirilmiş; her biri için kanıt, erteleme veya kapsam dışı bırakma kararı verilmiştir. GY-08 kapılarının durumu GY-09 kabulünün içinde yanlışlıkla başarılı gösterilemez.

## 14. Uygulama sırası ve değişiklik kontrolü

GY-09 tek bir yol haritası aşamasıdır; bu bölüm bağımsız yeni alt-aşamalar oluşturmaz. Uygulama çalışması aşağıdaki mantıksal bağımlılık sırasını izler:

1. Mevcut LocalArea, MacroGeography, SimulationPipeline, WorldClock ve SaveGame API'lerinin kod denetimi; eksik eşleme ve sahipliklerin kanıtlanması.
2. Bölgesel lifecycle/continuation veri modeli ve canonical persistence sözleşmesi.
3. Sistem capability kaydı ve LOD-H/M/L policy değerlendirmesi.
4. Deterministik aktivasyon/deaktivasyon ve transaction sınırları.
5. Olay kaydı, sıralama, retention ve idempotent delivery.
6. Catch-up yürütümü ve GY-07/GY-08 entegrasyon adapter'ları.
7. Save/Load, determinism, benchmark, bellek ve CI doğrulaması.

Bu sıra yeni roadmap stage veya alt-stage değildir; tek GY-09 uygulamasının bağımlılık sırasıdır. Mevcut çalışan kod, API veya modül ancak somut sözleşme ihlali/ölçülmüş darboğaz kanıtıyla değiştirilir. İlk uygulama tek iş parçacıklı kalır.

## 15. Açıkça ertelenen kararlar

Aşağıdaki konular GY-09 v1.0 için bağlayıcı varsayılanlarla sınırlandırılmıştır; ölçüm veya yeni sistem gereksinimi olmadan kapsam genişletilmez:

- LOD aktivasyon mesafeleri ve bölge başına bütçeler: sabit sayısal eşik yok; policy/config ve benchmark ile belirlenecek.
- Her sistem için LOD-M/LOD-L algoritması: yalnızca capability bildirimi ve exact/approximate kanıtı olan sistemler kullanabilir; diğerleri exact/deferred davranır.
- Bounded approximation hata toleransları: her sistem kendi teknik sözleşmesinde tanımlar; global tolerans uydurulmaz.
- Important olay türlerinin oyun tasarımı kataloğu: her olay üreticisi kendi sınıflandırmasını tanımlar; GY-09 altyapısı kayıp önleme ve sıralama sağlar.
- Olay retention süresi: olay türü/persistence kuralı belirler; pending önemli olaylar silinemez.
- Paralel yürütme ve çoklu thread: GY-09 v1 kapsamı dışındadır.
- Fiziksel 4 GiB hedef makinede doğrudan ölçüm: mevcut kullanıcı makinesi/benchmark ortamı kullanılabilir olduğunda ayrıca raporlanır; CI proxy bunun yerine geçmez.

## 16. Aşama geçiş ilkesi

Bu sözleşme GY-09 uygulamasının bağlayıcı mimari referansıdır. Kod dalında sözleşmeye aykırı davranış görülürse önce somut dosya/test/commit kanıtı çıkarılır; çözüm mimari dalda güncellenir ve uygulama dalına kontrollü biçimde aktarılır.

GY-09'un başlatılması, GY-08'in resmî teknik kabul aldığı anlamına gelmez. GY-08 kabul kaydı ve kapanış raporundaki açık kapılar ayrı tutulur. GY-09 teknik kabulü, bu sözleşmedeki bütün kabul ölçütleri için son commit'e bağlı kanıt gerektirir.


## 17. Uygulama öncesi denetim uzlaştırması — v1.1

Bu bölüm, GY-09 kod denetiminde görülen mevcut altyapı ile v1.0'ın varsayımları arasındaki farkları bağlayıcı biçimde çözer. Bu bölüm, önceki maddelerdeki örtük/kanıtlanmamış uygulama varsayımlarına üstün gelir.

### 17.1 LocalArea ve makro örnek sahipliği

LocalArea'nın tek lifecycle birimi olması kararı korunur; ancak mevcut kodda LocalArea ile MacroGeography örnekleri arasında hazır, doğrulanmış sahiplik kaydı bulunduğu varsayılmaz. GY-09 uygulaması öncesinde açık ve deterministik bir association/adapter tasarlanıp doğrulanmalıdır.

- Her simülasyona katılan makro örnek, tam olarak bir LocalArea'ya atanmalıdır.
- Atanmamış veya birden fazla LocalArea'ya atanmış örnekler doğrulama hatasıdır; örtük nearest-neighbour, koordinat yuvarlama veya runtime tahminiyle sahiplik kurulamaz.
- Eşleme canonical sırada üretilebilir/serialize edilebilir, world seed/config ve schema sürümüyle uyumlu, kararlı ve hash-test edilebilir olmalıdır.
- Eşleme dışındaki coğrafi kayıtların simülasyona katılmadığı açıkça sınıflandırılmalıdır.
- GY-05/06/07/08 authoritative kayıtlarının bölgesel seçimi bu association üzerinden yapılır; LocalArea ID ile makro grid indeksinin aynı tip/kimlik olduğu varsayılmaz.

**Kapı A:** Sahiplik association'ı, cardinality/coverage invariant testleri ve örnek bir dünya için doğrulama kanıtı olmadan lifecycle/catch-up kodlaması başlamaz.

### 17.2 WorldDefinition ayrımı ve composition root

Kod tabanındaki `eldoria::world::WorldDefinition` coğrafi/world-boundary tanımı ile `eldoria::simulation::WorldDefinition` takvim/simülasyon konfigürasyonu ayrı sorumluluklar olarak kalır. Bunlar birleştirilmez, yeniden adlandırılmaz veya semantik olarak birbirinin yerine kullanılmaz.

WorldId, coğrafi WorldDefinition, simulation/calendar config ve ilgili immutable artifact'leri bir araya getiren doğrulanmış composition-root bağlamı/adapter açıkça tanımlanır. WorldInstance'ın tek başına coğrafi sahipliği taşıdığı varsayılmaz. GY-09 bölge kayıtları bu doğrulanmış bağlamdan WorldId ve association alır.

**Kapı B:** İki WorldDefinition türünün bağlandığı composition-root noktası, ownership/lifetime ve validation kuralları kod öncesi tasarımda gösterilmelidir.

### 17.3 Bölgesel yürütüm ve WorldClock

Mevcut SimulationRuntime/WorldClock küresel dünya zamanının tek otoritesidir. Bölgesel catch-up, global SimulationPipeline'ı LocalAreaId parametresiyle tekrar çağırmak veya WorldClock'u bölge başına ilerletmek değildir.

GY-09, sabitlenmiş global target WorldTick/calendar snapshot'ı alan, bölgeye ait sistem state slice'larını seçen ve yalnızca seçilen bölgenin eksik cadence'lerini işleten bir regional execution context/adapter tanımlar. Bu yürütüm global WorldClock değerini değiştiremez. GY-07/GY-08 ve diğer ilgili sistemlerde bölgesel state selection/mutation sınırı açık API ile gösterilmelidir; dünya çapındaki yan etkiler ve cross-region dependencies ayrıca sıralanıp yönetilmelidir.

**Kapı C:** Bir bölgenin catch-up'ının başka LocalArea state'ini değiştirmediğini ve global WorldClock'u ilerletmediğini gösteren isolation test tasarımı ve API kontratı kodlamadan önce hazır olmalıdır.

### 17.4 Tek scheduler otoritesi ve bölgesel olaylar

Mevcut global scheduler zamanlama/dispatch otoritesi olarak kalır; GY-09 ikinci bir scheduler veya ikinci dünya zaman çizelgesi oluşturmaz. Bölgesel sahiplik, producer identity, importance/retention sınıfı, deterministic ordering ve idempotency receipt bilgileri mevcut scheduler/persistence akışına entegre edilir veya açık bir durable event-ledger adapter'ı ile temsil edilir. Adapter ayrı zaman otoritesi olamaz ve scheduler ile çelişen dispatch sırası tanımlayamaz.

Scheduler'ın mevcut snapshot'ının yalnızca pending event'leri kapsaması, processed idempotency/receipt bilgisinin gereksiz olduğu anlamına gelmez. Tekrar yükleme ve catch-up'ta çift teslimi engelleyen kalıcı sequence/receipt sınırı tasarlanmalıdır. Önemli olayların pending/processed yaşam döngüsü aynı transaction/commit sınırında authoritative state ile tutarlı olmalıdır.

**Kapı D:** Global scheduler ile bölgesel event metadata/receipt arasındaki sahiplik, sıralama, retry ve persistence modeli belirlenmeden event implementation başlamaz.

### 17.5 Transaction ve persistence composition

GY-09 lifecycle, regional execution, event receipt ve catch-up continuation kayıtlarının mevcut SaveGame/SnapshotParticipant composition root üzerinden nasıl kaydedildiği somutlaştırılır. Yeni genel persistence sistemi kurulmaz. Katılımcıların kayıt/başlatılma sırası, snapshot consistency, rollback/commit ve restore sonrası validation açıkça tanımlanır.

**Kapı E:** Save/Load sırasında Active/Remote/CatchingUp kayıtlarının tutarlı snapshot veya güvenli continuation olarak nasıl temsil edildiği, fail/rollback davranışıyla birlikte tasarım ve test kapsamına alınmalıdır.

### 17.6 Kodlamaya geçiş kontrol listesi

GY-09 uygulama dalında ilk lifecycle veya catch-up kodu yazılmadan önce aşağıdaki maddelerin tamamı tasarım/denetim kanıtıyla işaretlenmiş olmalıdır:

- [ ] LocalArea ↔ MacroSample association ve tam/tekil sahiplik invariant'ları (Kapı A).
- [ ] Geography + simulation WorldDefinition composition root ve WorldId doğrulaması (Kapı B).
- [ ] Region-scoped execution API; global clock advancement yok; GY-07/08 state isolation (Kapı C).
- [ ] Tek scheduler authority; regional event metadata, durable receipts, idempotent delivery (Kapı D).
- [ ] SaveGame/SnapshotParticipant composition, atomic commit/rollback ve restore continuation (Kapı E).
- [ ] CI workflow branch filters ve quality-file discovery, GY-09 feature branch/test kapsamını içerecek biçimde güncellenecek; mevcut çalışan CI varken yeni run başlatılmayacak.
- [ ] Test planı, exact parity/isolation/idempotency/rollback için test-first acceptance senaryolarını içerir.

Bu checklist, GY-09'u yeni alt aşamalara bölmez; tek aşamanın kodlama öncesi zorunlu mimari hazırlık kapılarıdır. Bir kapı başarısızsa ilgili kod yolu başlatılmaz; gerekli düzeltme bu sözleşmede veya ADR'de gerekçeli şekilde yapılır.

### 17.7 Denetim kaynaklarının statüsü

Bu revizyon, GitHub kod ağacı ve mevcut sözleşme/CI kayıtları üzerinden yapılan başlangıç denetimini yansıtır. CMake/Catch2/CTest düzeninde doğrudan blocker saptanmamıştır; bu, GY-09 CI veya kabul kanıtı değildir. GY-08 açık kalite kapıları (format, clang-tidy, benchmark, peak RSS, golden hash doğrulaması) ayrı tutulur ve GY-09'un başarılı olmasıyla otomatik kapanmaz.


## 18. A–E kapılarının tasarım uzlaştırması — v1.2

Bu bölüm, §17'deki uygulama öncesi kapıların kesin çözümünü bağlayıcı hale getirir. Ayrıntılı builder, ownership, transaction, persistence ve test matrisi [GY-09 Uygulama Öncesi Tasarım Netleştirmesi §5](stage-9-preimplementation-design.md#5-ae-mimari-kapilarinin-kesin-cozumu--v10) belgesindedir.

1. **Kapı A kapandı (tasarım):** MacroSampleKey WorldId + row-major sample index'tir. Sahiplik yalnız MacroGeography::sample_bounds() yarı açık geometrisi ve doğrulanmış LocalArea ancestor zinciriyle kurulur. Her katılan sample tam bir LocalArea'ya veya açık exclusion kaydına gider. Partial/straddling, unmapped, duplicate ve foreign-world girdiler fail-closed reddedilir. Canonical association hash/schema ile sürümlenir.
2. **Kapı B kapandı (tasarım):** world::WorldDefinition coğrafi, simulation::WorldDefinition takvim/simülasyon tanımı olarak ayrı kalır. Composition root yeni WorldManager değildir; mevcut WorldSession çevresindeki doğrulanmış immutable Gy09WorldContext seam'idir. Immutable generation artifacts shared-const, mutable authoritative session state tek sahipli olur. Composition fingerprint tüm world/seed/bounds/schema/upstream hash kimliklerini doğrular.
3. **Kapı C kapandı (tasarım):** Regional executor yalnız LocalArea-scoped sistemlere dar read/write set sunar; mutable WorldClock veya global pipeline sunmaz. Mevcut GY-07 bitki yayılımı sınır aşabildiği ve GY-08 ledger world-global olduğu için bu iki sistem v1'de LocalArea'ya bölünmez; her dünya gününde global barrier altında bir kez ExactSequential yürür. Bu, mevcut GY-07/08 authoritative algoritmalarını değiştirmeden koruyan bağlayıcı kapsam kararıdır. Bölgesel isolation testleri yalnız regional-scope sistemlere uygulanır; GY-07/08 için global exact parity/once-per-day kanıtı aranır.
4. **Kapı D kapandı (tasarım):** Mevcut scheduler tek otoritedir; EventOrderKey sırası korunur. Event metadata ve durable receipt EventId ile sidecar participant/state içinde tutulur. Scheduler candidate tamamlanıp doğrulanmadan authoritative state/receipt publish edilmez. Publish yalnız no-fail swap işlemlerinden oluşur; Important/Critical event kapasite hatası sessiz drop değil backpressure'dır.
5. **Kapı E kapandı (tasarım):** Mevcut SaveGame/SnapshotParticipant ve WorldSessionSlot kullanılır. GY-09 participant association/composition fingerprint, lifecycle, CatchingUp continuation, event metadata ve receipts taşır; GY-07/08 state kopyalamaz. Restore staging session'da tamamlanır; cross-participant doğrulama sonrası slot swap yapılır. CatchingUp continuation tam sonraki deterministik işlemi saklar.

**Kapı durumu ayrımı:** §17 A–E mimari karar kapıları tasarım düzeyinde CLOSED'dur. Kod, test, CI, benchmark ve GY-09 teknik kabul kapıları henüz açık kalır; bu bölüm bunların tamamlandığına dair kanıt değildir. Uygulama branch'i bu sözleşme ve tasarım belgesini izlemelidir. GY-08'in açık kalite kapıları ayrıca korunur.
