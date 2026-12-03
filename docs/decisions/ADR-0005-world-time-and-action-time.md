# ADR-0005: Dünya Zamanı ve Aksiyon Süreleri

- Durum: Kabul edildi
- Tarih: 2026-11-29
- Karar alanı: WorldClock, simülasyon zamanlaması, aksiyon süreleri, zaman atlaması ve dünya takvimi

> **Uygulama durumu (2026-12-02):** Bu ADR'de tanımlanan Dünya Zamanı Çekirdeği Aşama 1–8 kapsamı tamamlanmış ve mevcut kapsamıyla kapatılmıştır. Uygulama ve kabul kanıtlarının güncel, birleştirilmiş kaydı [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md) belgesidir. Bu ADR mimari karar kaydı olarak yürürlüktedir; aşağıdaki tarihsel aşama planı güncel yapılacak işler listesi değildir.

## Bağlam

Eldoria; oyuncudan bağımsız ilerleyen NPC'ler, topluluklar, ekonomi, ekoloji, fraksiyonlar ve uzak bölgeleri içeren yaşayan bir dünya simülasyonu hedefler. Bu sistemlerin aynı zaman çizelgesini kullanması gerekir. Aksiyonların kendi saatlerini oluşturması veya dünya zamanını tüketmesi, sistemler arasında zaman çakışmalarına ve oyuncu/NPC davranışlarının farklılaşmasına yol açar.

Ayrıca oyun görüntüleme kare hızı (FPS), simülasyonun ilerleme hızıyla aynı kavram değildir. Zaman atlama ihtiyacı da normal akışta zaman hız çarpanı kullanmaktan farklıdır: oyuncu dinlenme, uyku, bekleme veya uygun uzun süreli faaliyetler sırasında belirli bir oyun süresinin geçirilmesini isteyebilir.

## Karar

Eldoria tek bir otoriter dünya saati kullanacaktır. Dünya zamanı aksiyonlardan bağımsız ilerler; oyuncu ve NPC aksiyonları bu ortak dünya zamanına göre değerlendirilir.

### 1. Tick ve takvim temel ölçeği

- Dünya tick türü C++ tarafında `std::uint64_t` tabanlı `WorldTick` olacaktır.
- Normal simülasyon hedef frekansı saniyede 60 tick'tir.
- 1 tick = 1/60 oyun içi saniye.
- 60 tick = 1 oyun içi saniye.
- Normal akışta 1 gerçek saniye, 1 oyun içi saniyeye karşılık gelir.
- 1 oyun dakikası = 3.600 tick.
- 1 oyun saati = 216.000 tick.
- Standart Eldoria takviminde 1 gün = 5.184.000 tick; 1 ay = 30 gün; 1 yıl = 12 ay = 360 gündür.

Tick çözünürlüğü ile her oyun sisteminin güncelleme frekansı aynı şey değildir. Simülasyonun ana sabit adımı 60 Hz hedefler; uzak bölge, ekonomi veya ekoloji gibi sistemler tanımlı toplulaştırılmış zaman aralıklarıyla çalışabilir. Bu sistemler yine aynı WorldClock zaman çizelgesine bağlıdır.

### 2. Gerçek zaman ölçümü ve sabit adım

- Gerçek geçen süre monoton ve yüksek çözünürlüklü bir saat kaynağıyla ölçülür.
- İlk platform adaptöründe SDL3 `SDL_GetPerformanceCounter()` ve `SDL_GetPerformanceFrequency()` kullanılabilir.
- SDL3 yalnızca platform zaman kaynağıdır; Core veya Simulation katmanları SDL türlerine/API'lerine bağımlı olmayacaktır.
- `SimulationRuntime` gerçek süreyi biriktirir ve her 1/60 saniyelik simülasyon dilimi için bir sabit simülasyon adımı yürütür.
- Render FPS'si simülasyon tick sayısını belirlemez. Bir görüntü karesi sıfır, bir veya birden fazla simülasyon adımı içerebilir.
- Biriken süreyi silen "drop accumulated time" politikası kullanılmayacaktır.
- İşlem yükü nedeniyle simülasyon geride kalırsa zaman borcu korunur ve sonraki karelerde işlenir. Kare başına çalışma sınırı uygulanabilir; bu sınır zaman borcunu silme yetkisi vermez.
- Geride kalma ve işleme maliyeti ölçülüp tanılanabilir olmalıdır.
- Pause durumunda dünya simülasyonu ve WorldClock ilerlemez. UI ve gerekli platform olay işleme devam edebilir.
- Oyun kapalıyken offline dünya ilerlemesi yapılmaz.

Gerçek zaman biriktiricisinin sayısal temsili, kayan nokta birikim hatasını önleyecek şekilde tasarlanmalıdır. Sayaç farkı/frekansı rasyonel veya tamsayı tabanlı dönüşümle tick biriktiricisine aktarılmalı; yuvarlama kalıntısı korunmalıdır. Gerçek zaman ölçümü ile duvar saati/takvim saati birbirine karıştırılmamalıdır.

### 3. Dünya saati ve sahiplik

- `WorldClock` oturumun tek dünya tick değerini tutar.
- Dünya tick'ini yalnızca yetkili simülasyon zaman yürütücüsü ilerletebilir.
- Aksiyonlar ve dünya sistemleri WorldClock değerini okuyabilir; kendi başlarına global zamanı artıramaz.
- Bir simülasyon adımında global zaman yalnızca bir kez ilerletilir. Her alt sistemin aynı geçen süreyi tekrar global saate eklemesine izin verilmez.
- Dünya zamanı oturum durumudur; aynı World Definition'dan başlayan bağımsız World Instance'lar kendi saatlerine ve ilerleyişlerine sahiptir.

### 4. Aksiyon süreleri

Aksiyonlar kendi saatlerini veya global zaman tüketimini oluşturmaz. Başlangıç, bitiş/hedef süre, durum ve ilerleme bilgileri ortak WorldClock'a göre tutulur.

Sabit süreli bir aksiyon için başlangıç tick'i ve hedef bitiş tick'i saklanabilir. Değişken hızlı faaliyetler (ör. iş gücü, araç, kaynak veya koşullara göre ilerleyen üretim) geçen dünya tick aralığını kendi ilerleme fonksiyonlarıyla işler.

Oyuncu ve NPC aynı ActionSystem sözleşmesini kullanır. Aksiyon yaşam döngüsü en azından başlatma, çalışma, tamamlanma, kesilme ve iptal durumlarını ayırt etmelidir. Pause, dünya zamanını durdurduğu için zaman temelli aksiyonların ilerlemesini de durdurur.

Sürekli hareket gibi sistemler yalnızca "her adımda global saate süre ekle" biçiminde modellenmez. Hareket, simülasyon zaman adımlarında hız ve geçen süre üzerinden ilerler. Daha önce belirlenen 30 tick normal adım ritmi, prototipte doğrulanacak hareket/animasyon referansıdır; her adımda karakteri durduran komut tabanlı bir zaman tüketimi değildir.

### 5. Zaman atlaması

Genel amaçlı 2x/4x/8x zaman hızlandırma özelliği sunulmayacaktır. Oyuncu dinlenme, uyku, bekleme veya uygun uzun süreli faaliyet bağlamında hedef süre belirleyebilir.

TimeSkipController, seçilen oyun saati/dakikayı WorldTick cinsinden hedef zamana dönüştürür ve simülasyondan bu aralığı işlemesini ister. Zaman atlaması gerçek zamanlı bekleme değildir.

Zaman atlaması WorldClock'u olayları işlemeden doğrudan ileri yazamaz. İstenen aralık:
1. zamanlanmış olayların zaman noktalarına bölünür,
2. ilgili simülasyon sistemleri her aralığı işler,
3. olaylar kararlı ve deterministik sırayla yürütülür,
4. kritik kesilme koşulları değerlendirilir,
5. kesilme yoksa hedef tick'e ulaşılır.

Her simülasyon sistemi her tick'te tam ayrıntılı çalışmak zorunda değildir. Uzak/özet simülasyon, geçen aralığı sistemin tanımlı toplu ilerletme kurallarıyla hesaplayabilir. Ancak önemli olaylar, olay sıralaması ve durum geçişleri kaybolmamalıdır. Normal akış ve zaman atlaması farklı dünya kuralları veya farklı sonuç üreten iki ayrı simülasyon uygulaması olmayacaktır.

### 6. Zaman atlamasının kesilmesi

Zaman atlaması yalnızca oyuncuyu doğrudan etkileyen veya oyuncunun müdahalesini gerektiren kritik olaylarda kesilir. Her dünya olayı zaman atlamasını durdurmaz.

Kritiklik, olay türü ve oyuncuyla ilişkisi üzerinden açık bir politika ile belirlenir. Örnekler: oyuncuya saldırı, oyuncunun bulunduğu yerde doğrudan tehlike veya oyuncunun hayatta kalmasını etkileyen acil durum. Uzak bir bölgede gerçekleşen ve oyuncunun müdahalesini gerektirmeyen olaylar simülasyonda işlenir ancak tek başına zaman atlamasını kesmez.

Kritik olay sınıflandırması, olay sistemi ve oyun tasarımı olgunlaştıkça veri/sözleşme üzerinden genişletilebilir olmalıdır.

### 7. Dünya takvimi

- Takvim tanımı World Definition kapsamındadır.
- Her World Definition kendi WorldCalendar yapılandırmasını ve takvim sürümünü taşıyabilir.
- World Instance, kullandığı World Definition/takvim sürümüne referans verir.
- WorldClock yalnızca monoton tick sayısını tutar; tarih, ay, yıl, hafta ve mevsim gösterimleri WorldCalendar tarafından hesaplanır.
- Takvim tanımı değiştiğinde geçmiş WorldTick değerleri değiştirilmez. Takvim, tick değerini yorumlar.
- Standart Eldoria takvimi varsayılan tanımdır; ay isimleri, hafta düzeni, mevsim uzunlukları ve başlangıç epoch'u ayrı içerik kararıdır.

### 8. Determinizm ve olay sırası

Aynı başlangıç durumu, aynı simülasyon sürümü ve aynı olay girdileriyle aynı simülasyon sırası ve sonuçlar hedeflenir. Aynı tick'te gerçekleşen olaylar açık ve kararlı bir sıralama kuralına sahip olmalıdır. Önerilen sıralama anahtarı: gerçekleşme tick'i, olay önceliği ve benzersiz/kararlı olay kimliği veya sıra numarası.

Olaylar birden fazla kez işlenmemelidir. Kayıt/yükleme, zaman atlaması ve bölge ayrıntı seviyesi geçişlerinde olay kimliği ve işlenme durumu korunmalıdır. Çok iş parçacıklı yürütmede olay sırası ve veri sahipliği açıkça tanımlanmalıdır.

### 9. Persistence

Save Game en azından şunları korumalıdır:
- World Definition kimliği ve sürümü,
- World Instance'ın WorldTick değeri,
- kullanılan WorldCalendar kimliği/sürümü,
- devam eden aksiyonların durumları ve bitiş/ilerleme bilgileri,
- bekleyen zamanlanmış olaylar ve kararlı kimlikleri,
- simülasyon sistemlerinin gerekli devam durumları.

Yükleme sonrasında aynı olayın ikinci kez çalışması, aynı ödülün iki defa verilmesi veya aksiyonun tekrar tamamlanması engellenmelidir. Kayıt şeması sürümlenmelidir. Oyun kapalıyken geçen gerçek süre dünya zamanına eklenmez.

## Mimari bileşenler

- **WorldClock:** Tek oturumun otoriter WorldTick değerini tutar.
- **SimulationRuntime:** Gerçek zaman kaynağını, sabit adım biriktiricisini, carry politikasını ve pause durumunu yönetir.
- **WorldCalendar:** WorldTick değerini World Definition'a ait takvim tanımına dönüştürür.
- **SimulationScheduler:** Zamanlanmış olayları kararlı sırayla yürütür.
- **ActionSystem:** Oyuncu ve NPC aksiyonlarının yaşam döngüsünü ve dünya zamanı temelli ilerlemesini yönetir.
- **TimeSkipController:** Hedef süreyi hesaplar, simülasyon aralıklarının işlenmesini koordine eder ve kritik kesilme politikasını uygular.
- **TimePersistence:** Saat, takvim referansı, aksiyonlar, olaylar ve gerekli simülasyon devam durumunu kaydeder.

Bu bileşenler ayrı sınıflar olmak zorunda değildir; modül sınırları ve sorumlulukları korunarak uygulama ayrıntısı prototipte belirlenebilir.

## Sonuçlar ve riskler

Olumlu sonuçlar:
- Oyuncu ve NPC'ler aynı zaman ve aksiyon kurallarını kullanır.
- Render FPS'si simülasyon doğruluğunu belirlemez.
- Uzun süreli faaliyetler ve uyku/dinlenme doğal biçimde modellenir.
- Zaman atlaması yaşayan dünya olaylarını atlamadan hızlı ilerleyebilir.
- World Definition başına takvim desteği sağlanır.
- Uzak simülasyon aynı zaman çizelgesini kullanır.

Dikkat edilmesi gerekenler:
- Carry politikası yoğun yükte simülasyonun gerçek zamandan geride kalmasına neden olabilir; performans ölçümü ve yük yönetimi gerekir.
- Zaman atlaması için her sistemin aralık bazlı/toplu ilerletme sözleşmesi tanımlanmalıdır.
- Deterministik olay sırası ve kayıt/yükleme idempotency kuralları önemlidir.
- 60 Hz ana simülasyon adımı, her alt sistemin 60 Hz güncellenmesini zorunlu kılmaz.
- `uint64_t` süreleri için tick ekleme ve süre çarpımlarında taşma kontrolü yapılmalıdır.

## Kabul ölçütleri

1. 60 gerçek saniye normal akışta 3.600 dünya tick'i üretmelidir.
2. Render FPS değişse de aynı gerçek süre sonunda aynı tick sayısı hedeflenmelidir.
3. Biriken süre hiçbir koşulda sessizce silinmemelidir.
4. Pause sırasında WorldClock ve dünya aksiyonları ilerlememelidir.
5. Oyun kapalıyken dünya zamanı ilerlememelidir.
6. Sabit süreli aksiyon, hedef WorldTick'te bir kez tamamlanmalıdır.
7. Oyuncu ve NPC aksiyonları aynı ActionSystem sözleşmesini kullanmalıdır.
8. Zaman atlaması hedef tick'i doğru hesaplamalı ve aradaki önemli olayları işlemelidir.
9. Kritik olay zaman atlamasını kesmeli; kritik olmayan uzak olay tek başına kesmemelidir.
10. Aynı tick'teki olaylar deterministik sırada ve yalnızca bir kez işlenmelidir.
11. Aynı World Definition'dan açılan iki World Instance'ın saatleri ve ilerleyişleri birbirinden bağımsız olmalıdır.
12. Farklı World Definition takvimleri aynı WorldTick altyapısını kullanabilmelidir.
13. Kayıt/yükleme devam eden aksiyon ve bekleyen olayların durumunu korumalıdır.

## Açık bırakılan uygulama ayrıntıları

- Takvim epoch'u, ay/gün adları, hafta düzeni ve mevsim tanımları.
- Kritik olayların tam sınıflandırması ve kesilme öncelikleri.
- Her simülasyon sisteminin toplu zaman ilerletme algoritması.
- Aynı tick'teki olay öncelik tablosu.
- Gerçek zaman biriktiricisinin kesin tamsayı/rasyonel uygulaması.
- Normal simülasyonun yük altında geride kalma eşikleri ve tanılama biçimi.
- Aksiyonların birlikte yürütülebilme/çatışma kuralları.
- Hareketin 30 tick adım ritmiyle mesafe ve animasyon ilişkisi.

Bu ayrıntılar ana mimari kararları değiştirmeden ilgili teknik aşamalarda prototip ve testlerle karara bağlanacaktır.


## 10. Tick yürütme sözleşmesi — 2026-11-29 tasarım güncellemesi

Önceki kararların uygulama sözleşmesini netleştirmek üzere ayrıntılı teknik tasarım [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md) belgesine taşınmıştır. Bu güncelleme 60 Hz, carry, critical, tek WorldClock ve SDL3 bağımsızlığı kararlarını değiştirmez.

Bağlayıcı ek kararlar:

1. `SimulationRuntime` bir tick'i doğrudan WorldClock'a eklemek yerine `SimulationPipeline` üzerinden yürütür.
2. Tick'in olay, dünya geçişi, aktör/sürekli simülasyon, aksiyon ve doğrulama fazları sabit ve belgelenmiş sırayla çalışır.
3. WorldClock yalnızca bütün tick fazları başarılı olup commit edildikten sonra hedef tick'e ilerler. Pending tick de yalnızca bu başarıdan sonra tüketilir.
4. Pipeline hatasında saat ve pending tick değişmez. Sistemlerin kısmi yan etkilerini önlemek için prepare/evaluate ve validate/commit ayrımı uygulanır. Güvenli biçimde geri alınamayan commit hatası otomatik tekrar edilmez; runtime fail-stop duruma geçer.
5. Deterministik sıra; sabit sistem kayıt sırası, olaylarda `(scheduled_tick, priority, stable_sequence)` anahtarı ve deterministik RNG akışlarıyla sağlanır. İlk çekirdek sürümünde simülasyon pipeline'ı tek iş parçacıklıdır.
6. Zaman atlaması hedef tick'e doğrudan yazamaz. Olay ve sistem sınırlarında segmentlenir; toplu ilerleme yalnızca normal tick yürütmesiyle eşdeğer sonuç verdiği sözleşmeyle kanıtlanabilen sistemlere açıktır.
7. Save/load; WorldTick yanında bekleyen olay kimliklerini/sıralarını, aksiyon devam durumlarını, RNG durumlarını ve sürüm referanslarını korur. Monoton sayaç örneği oturumlar arasında taşınmaz.

**Tarihsel uygulama planı — ilk kod aşaması:** İlk kod aşamasının kapsamı yalnızca tick pipeline, Runtime entegrasyonu, WorldClock commit sınırı ve bunların kontrollü testleriydi. Olay sistemi, takvim, zaman atlaması, aksiyon ve persistence sonraki aşamalarda tamamlandı. Bu paragraf başlangıçtaki aşamalı geliştirme sırasını korur; güncel aşama durumu için yukarıdaki uygulama durumu notu ve birleşik tamamlanma belgesi esas alınmalıdır.
