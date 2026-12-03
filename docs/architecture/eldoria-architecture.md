# Eldoria — Mimari Tasarım Belgesi

- Durum: Tarihsel başlangıç mimarisi — güncel teknik sözleşmeler için kanonik belge değildir
- Sürüm: 0.2
- Ana dil: C++20
- Proje: `trippes/eldoria_c-`
- Kapsam: Eldoria RPG'nin bağımsız oyun kod tabanı ve kendi geliştirilecek oyun altyapısı

> **Belge durumu:** Bu belge projenin başlangıç vizyonunu ve ilk mimari taslağını korur. Aşama 0 güncel bir bekleyen iş değildir. Uygulanmış sistemlerin bağlayıcı teknik ayrıntıları ilgili kanonik mimari belgelerde, kabul durumu ise `docs/roadmap/development-roadmap.md` içinde tutulur. Bu taslak, daha yeni teknik sözleşmelerin yerine geçmez.

## 1. Vizyon ve mimari hedef

Eldoria, birden fazla kıta ve çok sayıda coğrafi bölge içeren, prosedürel olarak oluşturulan ve zaman içinde kendi faaliyetlerini sürdüren büyük ölçekli bir oyun dünyasıdır.

Geliştirme sırası sunum odaklı değil, dünya odaklıdır. Öncelik; dünya modelini, coğrafyayı, doğal sistemleri, canlıları ve toplulukları oluşturmak; oyuncuyu daha sonra bu dünyanın parçası hâline getirmektir.

Proje hazır bir oyun motoruna dayanmayacaktır. Oyun döngüsü, dünya modeli, prosedürel üretim, simülasyon, veri yönetimi ve render mimarisi proje kapsamında geliştirilecektir. SDL3 gibi platform kütüphanelerinden yararlanılabilir; bu kütüphaneler oyun motoru veya oyun mimarisi yerine geçmez.

Temel hedefler:

1. Dünya simülasyonunu grafik ve ses sistemlerinden bağımsız tutmak.
2. Büyük dünyayı hiyerarşik ve bölgesel olarak temsil etmek.
3. Yakın ve uzak bölgelerde farklı simülasyon ayrıntı düzeyleri kullanmak.
4. Prosedürel üretimi deterministik, tekrarlanabilir ve test edilebilir tasarlamak.
5. Modüllerin sorumluluklarını ve bağımlılık yönlerini açıkça tanımlamak.
6. Dünya verisini görsel sunumdan bağımsız kaydedip yükleyebilmek.
7. Küçük, doğrulanabilir aşamalarla ilerlemek.

## 2. Kesinleşmiş temel kararlar

| Konu | Karar |
|---|---|
| Ana programlama dili | C++20 |
| Oyun motoru yaklaşımı | Hazır oyun motoru kullanılmayacak; oyun altyapısı proje içinde geliştirilecek |
| Dünya üretimi | Prosedürel |
| Dünya ölçeği | Birden fazla kıta ve çok sayıda bölge |
| Dünya geometrisi | Bölgesel (regional); dünya, kıta ve coğrafi bölge hiyerarşisiyle temsil edilir |
| Dünya oturumu türleri | Bağımsız prosedürel oturumlar ve ortak/sabit dünya tanımları birlikte desteklenir |
| Senaryo desteği | Önceden tanımlanmış dünya ve başlangıç senaryoları desteklenir |
| Oturum durumu | Dünya tanımı/başlangıç durumu ile her oyun kaydının ilerleyen durumu ayrıdır |
| Dünya hiyerarşisi | Dünya → kıtalar → coğrafi bölgeler → yerel alanlar → chunk/hücre/nesne |
| Uzak dünya simülasyonu | Hibrit; simülasyon ayrıntısı uzaklığa ve etkinlik önemine göre değişir |
| Görsel altyapı | Dünya simülasyonuyla paralel geliştirilecek |
| Simülasyon-görsel ayrımı | Simülasyon, renderer olmadan çalışabilmeli |
| İlk görsellerin amacı | Dünya üretimi ve simülasyonunu teknik olarak gözlemlemek ve doğrulamak |
| İlk geliştirme önceliği | Yaşayan dünya; menü, karakter sunumu ve animasyon değil |

## 2.1 Dünya oturumu ve dünya tanımı modeli

Eldoria aynı dünya altyapısını kullanan birden fazla dünya başlatma biçimini destekleyecektir:

- **Bağımsız prosedürel oturum:** Yeni oyun kaydı için yeni bir dünya seed'i ve üretim yapılandırması kullanılır. Her kayıt kendi dünya durumunu ve ilerleyişini taşır.
- **Ortak/sabit dünya tanımı:** Birden fazla oturum aynı dünya tanımını ve aynı başlangıç koşullarını kullanabilir. Tek oyunculu kayıtlar yine birbirinden bağımsız ilerleyebilir.
- **Özel senaryo:** Önceden hazırlanmış coğrafya, yerleşimler, topluluklar, tarihsel başlangıç durumu ve senaryo kuralları yüklenebilir.

Bu seçenekler ayrı dünya motorları değildir. Aynı World Foundation, World Generation, Simulation ve Persistence altyapısının farklı yapılandırmalarıdır.

### Dünya tanımı ile oyun oturumu ayrımı

- **World Definition:** Dünya kimliği, üretim seed'i, üretim algoritması sürümü, üretim parametreleri ve varsa senaryo tanımı.
- **World Instance / Session:** Belirli bir oyunun canlı dünya durumu, simülasyon zamanı, olayları ve değişiklikleri.
- **Save Game:** Bir oturumun devam ettirilebilmesi için gereken kalıcı durum ve referanslar.

Aynı World Definition birden fazla bağımsız World Instance tarafından kullanılabilir. Bu oturumlar aynı başlangıç koşullarından doğsalar da oyuncu kararları ve simülasyon ilerleyişiyle birbirlerinden ayrışabilir.

Ortak dünya tanımı, kendi başına eşzamanlı çok oyunculu veya oyuncular arasında paylaşılan canlı dünya anlamına gelmez. Kalıcı çevrimiçi dünya, ağ otoritesi, eşzamanlama ve çok oyunculu kuralları ileride ayrı mimari karar gerektirir.

### Tekrarlanabilir üretim

Aynı dünya tanımını yeniden oluşturmak için en azından şu bilgiler sürümlenmelidir:

- dünya seed'i,
- dünya üretim algoritması sürümü,
- üretim parametreleri ve yapılandırması,
- kullanılan içerik/veri tanımlarının sürümü,
- gerekiyorsa senaryo kimliği ve sürümü.

Aynı seed tek başına gelecekteki bütün sürümlerde bit düzeyinde aynı sonucu garanti etmez. Algoritma ve içerik sürümleri de eşleşmelidir. Üretim sonrası değişiklikler seed'den yeniden türetilmeye çalışılmamalı; oturum kaydında korunmalıdır.

## 3. Mimari katmanlar

### 3.1 Platform ve üçüncü taraf altyapı

İşletim sistemi ve harici kütüphanelerle iletişim kurar. Pencere, giriş aygıtları, dosya erişimi, iş parçacıkları ve grafik API'si gibi platform hizmetlerini kapsar.

Bu katman, dünya kurallarını veya oyun mekaniğini tanımlamaz.

### 3.2 Core

Diğer modüllerin kullanacağı temel ve mümkün olduğunca genel yetenekleri sağlar:

- temel türler ve kimlikler,
- matematik ve koordinat yardımcıları,
- deterministik rastgele sayı üretimi,
- saat ve zaman soyutlamaları,
- hata ve tanılama altyapısı,
- olay/mesaj sözleşmeleri,
- bellek ve kaynak yaşam döngüsü yardımcıları.

Core, World veya Simulation modüllerine bağımlı olamaz.

### 3.3 World Foundation

Dünyanın kalıcı yapısal modelini temsil eder:

- dünya kimliği ve üretim tohumu,
- kıta ve bölge hiyerarşisi,
- coğrafi alanlar,
- yerel alan ve chunk adresleme,
- arazi ve yükseklik verisi,
- su sistemleri,
- biyom ve doğal kaynak yerleşimi için temel veriler.

World Foundation, dünyanın ne olduğunu tanımlar; zaman içindeki davranışlarını tek başına yürütmez.

### 3.4 World Generation

Dünya başlangıç verisini deterministik biçimde üretir. Üretim aşamaları bağımsız ve sıralı modüller olarak tasarlanır. Örnek aşamalar:

1. Dünya topolojisi ve kıta yerleşimi,
2. büyük ölçekli yükseklik ve arazi biçimleri,
3. dağ sıraları, havzalar ve su akış sistemleri,
4. iklim girdileri,
5. biyom dağılımı,
6. doğal kaynak ve başlangıç ekolojisi.

Bir aşamanın girdileri ve çıktıları açıkça tanımlanmalıdır. Üretim, renderer gerektirmemelidir.

### 3.5 Simulation

Oluşturulmuş dünya durumunun zaman içinde değişmesini sağlar:

- dünya saati ve simülasyon adımları,
- iklim ve mevsim süreçleri,
- ekoloji ve popülasyonlar,
- bitki ve hayvan yaşam döngüleri,
- kaynak tüketimi ve yenilenmesi,
- canlıların faaliyetleri,
- ilerleyen aşamalarda toplumlar, yerleşimler ve ekonomi.

Simülasyon kuralları görsel kare hızına bağlanamaz. Görsel FPS ile simülasyon zamanı farklı kavramlardır.



## 3.5.1 Dünya zamanı ve aksiyon süreleri

Eldoria'nın dünya zamanı aksiyonlardan bağımsızdır. Her World Instance tek bir otoriter `WorldClock` taşır. Normal oyun akışında `SimulationRuntime`, monoton gerçek zaman kaynağından geçen süreyi ölçer ve 1/60 saniyelik sabit simülasyon adımları üretir. Her adım dünya saatini bir tick ilerletir. 60 tick bir oyun içi saniyedir; normal akışta gerçek zaman ve oyun zamanı 1:1 ilerler.

Tick çözünürlüğü, bütün alt sistemlerin güncelleme frekansı değildir. Render FPS'si simülasyon zamanını belirlemez. Simülasyon geride kaldığında birikmiş süre korunur (carry); kare başına çalışma sınırı yalnızca iş yükünü bölebilir, zaman borcunu silemez. Pause dünya simülasyonunu durdurur. Oyun kapalıyken offline ilerleme yoktur.

Oyuncu ve NPC aksiyonları kendi saatlerini oluşturmaz; başlangıç/bitiş tick'leri veya geçen dünya tick aralığı üzerinden ilerler. Sabit süreli faaliyetler hedef tick ile, değişken hızlı faaliyetler ise kendi ilerleme fonksiyonlarıyla temsil edilebilir. Hareket gibi sürekli sistemler geçen simülasyon süresini kullanır; adım başına global saate süre eklemez.

Genel zaman hızlandırma çarpanları sunulmaz. Dinlenme, uyku veya bekleme gibi bağlamlarda oyuncu bir süre seçebilir. `TimeSkipController`, hedef tick'i hesaplar ve ortak simülasyonun aradaki olayları işlemesini ister. Dünya saati, aralık işlenmeden doğrudan hedefe taşınamaz. Olay noktaları deterministik sırayla işlenir; uzak sistemler tanımlı toplu ilerletme kullanabilir. Oyuncuyu doğrudan ilgilendiren kritik olay zaman atlamasını keser; ilgisiz uzak olaylar tek başına kesmez.

Takvim, `World Definition` kapsamındadır. Her dünya kendi `WorldCalendar` tanımına ve sürümüne sahip olabilir. `WorldClock` yalnızca monoton tick değerini tutar; takvim bu değeri tarihe dönüştürür. Standart Eldoria takvimi 60 tick/saniye, 60 saniye/dakika, 60 dakika/saat, 24 saat/gün, 30 gün/ay ve 12 ay/yıl ölçeğini kullanır. Ayrıntılar ADR-0005'te tanımlanmıştır.



### Zaman altyapısının modül sınırları

Zaman sistemi, katmanlar arasındaki bağımlılık yönünü tersine çevirmemelidir:

- **Core:** `WorldTick`, tick aralığı/değer türleri, taşma denetimli süre matematiği ve takvimden bağımsız temel zaman sözleşmeleri. Core, SDL veya oyun dünyası davranışını bilmez.
- **Platform:** Monoton gerçek zaman kaynağının adaptörü. İlk uygulamada SDL3 performance counter kullanılabilir. Platform adaptörü geçen gerçek süreyi SimulationRuntime'a verir; WorldClock'u doğrudan değiştirmez.
- **Simulation:** `SimulationRuntime`, `WorldClock`, `SimulationScheduler`, `ActionSystem` ve `TimeSkipController` sahipliği. Bu modül gerçek zaman kaynağına soyut arayüz üzerinden erişir.
- **World Definition / World Foundation:** Sürümlenmiş `WorldCalendarDefinition` verisi ve dünya kimliği. Takvim tanımı dünya oturumunun yapılandırmasıdır; saat sayacı değildir.
- **Persistence:** WorldInstance tick değeri, takvim tanımının kimliği/sürümü, devam eden aksiyonlar, bekleyen olaylar ve sistemlerin devam durumlarını kaydeder.
- **Rendering:** Dünya zamanını ve gerekiyorsa görüntü interpolasyonu için sunulan snapshot verisini okur. Zamanı ilerletemez veya aksiyon tamamlayamaz.

### Normal simülasyon adımının veri akışı

1. Platform gerçek zaman adaptörü monoton sayaçtan yeni örnek alır.
2. SimulationRuntime sayaç farkını gerçek süre biriktiricisine ekler.
3. Biriktirici bir sabit adım eşiğine ulaştıkça SimulationRuntime bir simülasyon adımı yürütür.
4. Adımın başlangıç/bitiş WorldTick aralığı belirlenir.
5. Zamanlanmış olaylar, aksiyonlar ve etkin simülasyon sistemleri tanımlı faz/sıra kurallarıyla işlenir.
6. WorldClock ilerletmesi yetkili yürütücü tarafından tam bir kez uygulanır.
7. Render tarafına salt okunur ve tutarlı bir durum/snapshot sunulur.

Uygulamada adımın olayları işleme ve saat commit sırası tek bir sözleşme olmalıdır. Sistemlerin bir kısmı saati önceden artırıp bir kısmının eski saati görmesi gibi belirsiz bir ara durum oluşmamalıdır. Önerilen sözleşme, adım aralığını açıkça `[start_tick, end_tick)` veya eşdeğer bir aralık olarak tüm sistemlere sunmak ve adım sonunda `end_tick` değerini otoriter saat olarak commit etmektir.

### Zaman atlamasının veri akışı

1. Kullanıcı arayüzü, izin verilen bir faaliyet bağlamında süre talebini ActionSystem/TimeSkipController'a iletir.
2. TimeSkipController süreyi taşma denetimli biçimde WorldTick'e çevirir ve hedef tick'i belirler.
3. Scheduler, hedef aralıktaki sıradaki olay zamanını bulur.
4. Simülasyon sistemleri mevcut tick ile olay/ara hedef arasındaki aralığı kendi toplu ilerletme sözleşmeleriyle işler.
5. Aynı tick'e ait olaylar deterministik öncelik ve kararlı kimlik sırasıyla yürütülür.
6. Kritik olay politikası değerlendirilir. Kritik olay varsa zaman atlaması o olayın tutarlı biçimde işlendiği tick'te durdurulur.
7. Kritik olay yoksa sonraki olay noktasına veya nihai hedef tick'e ilerlenir.
8. Hedefe ulaşıldığında veya kesilme gerçekleştiğinde sonuç tutarlı bir dünya durumu olarak yayınlanır.

Zaman atlaması, milyonlarca tick için her sistemi milyonlarca kez çalıştırma zorunluluğu getirmez. Her sistem, hangi zaman aralığında tam tick simülasyonu, hangi aralıkta analitik/toplu güncelleme yapabileceğini tanımlamalıdır. Bu optimizasyon, olayları veya simülasyon kurallarını atlama izni değildir.

### Deterministik olay yürütme sözleşmesi

Aynı WorldTick'te birden fazla olay gerçekleşebilir. Olay sistemi yalnızca önceliğe göre sıralanıp eşitlikte belirsiz konteyner sırasına bırakılmamalıdır. Her olay için kararlı kimlik veya monoton sıra numarası bulunmalıdır. Sıralama anahtarı en azından:
1. `due_tick`,
2. tanımlı olay önceliği,
3. kararlı olay kimliği/sıra numarası
alanlarını içermelidir.

Olay işleme idempotent olmalı veya işlenme kaydıyla korunmalıdır. Kayıt yükleme ve zaman atlamasının kesilmesi, aynı olayın iki defa uygulanmasına yol açmamalıdır.

### 3.6 Persistence

Dünya kimliği, üretim tohumu, üretilmiş temel veriler ve üretimden sonra gerçekleşen değişiklikleri kalıcı hâle getirir.

Prosedürel olarak yeniden üretilebilen veriler ile sonradan değişmiş durum verileri ayrılmalıdır. Kayıt biçimi sürümlenebilir olmalıdır.

### 3.7 Rendering

Dünya ve simülasyon durumunu görsel olarak sunar:

- render backend,
- kamera ve görünür alan,
- arazi ve nesne çizimi,
- debug görselleştirme,
- ileride ışık, materyal, animasyon ve görsel efektler.

Renderer, simülasyonun sahibi değildir. Simülasyon verisini değiştiremez; görüntüleme için gerekli veriyi kontrollü bir arayüz veya salt okunur snapshot üzerinden alır.

### 3.8 App

Uygulama yaşam döngüsünü ve modüllerin bir araya getirilmesini yönetir:

- başlatma ve kapatma,
- konfigürasyon yükleme,
- ana çalışma döngüsü,
- sistemlerin oluşturulması,
- tanılama ve geliştirme kipleri.

App, bütün iş kurallarını kendi içinde barındıran bir dev sınıf hâline gelmemelidir.

## 4. Bağımlılık kuralları

İzin verilen genel bağımlılık yönü:

- Platform adaptörleri → Core sözleşmeleri
- World Generation → Core ve World Foundation
- World Foundation → Core
- Simulation → Core ve World sözleşmeleri
- Persistence → Core, World ve Simulation veri sözleşmeleri
- Rendering → Core ve görselleştirme için dışarı sunulan World/Simulation verileri
- App → modüllerin herkese açık arayüzleri

Yasaklar:

- Core, üst katmanları tanıyamaz.
- World Generation, SDL veya renderer kullanamaz.
- Simulation, pencere, grafik API'si veya FPS bilgisine bağımlı olamaz.
- Rendering, dünya kurallarını veya simülasyon durumunu doğrudan değiştiremez.
- Modüller birbirlerinin özel uygulama dosyalarına erişemez.
- Döngüsel modül bağımlılıkları kabul edilmez.

## 5. Bölgesel dünya modeli

Dünya aşağıdaki kavramsal hiyerarşiyle temsil edilir:

`World → Continent → GeographicRegion → LocalArea → Chunk → Cell/Entity`

Bu hiyerarşi, her seviyenin mutlaka aynı veri yapısıyla uygulanacağı anlamına gelmez. Her seviyenin kimliği, sınırları, koordinat sistemi ve veri sahipliği ayrıca tasarlanacaktır.

Açık bırakılan tasarım kararları:

- Dünya koordinatlarının düzlemsel, küresel projeksiyonlu veya başka bir modelde tutulması,
- kıta ve bölge sınırlarının nasıl tanımlanacağı,
- yerel alan ve chunk boyutları,
- yükseklik ve arazi verisinin çözünürlüğü,
- bölgeler arası geçiş ve komşuluk sözleşmeleri,
- üretim seed'inin bölgesel alt seed'lere ayrılması.

Bu kararlar prototip, ölçüm ve teknik tasarım ile verilecektir; varsayılan değerler kalıcı mimari kararı sayılmayacaktır.

## 6. Hibrit simülasyon modeli

Simülasyon ayrıntısı yalnızca oyuncuya uzaklığa göre belirlenmemelidir. Önemli bir olay, oyuncudan uzakta olsa da gerekli ayrıntıyla işlenebilmelidir.

İlk tasarım modeli:

- **Yüksek ayrıntı:** Oyuncu etkileşimi veya hassas canlı davranışı gereken etkin alanlar.
- **Orta ayrıntı:** Yakın çevredeki fakat tam etkileşim gerektirmeyen bölgeler.
- **Düşük ayrıntı / özet:** Uzak bölgelerde popülasyon, kaynak, üretim ve olayların toplulaştırılmış ilerleyişi.
- **Olayla yeniden etkinleşme:** Önemli olay veya bölgeye erişim olduğunda özet durumdan ayrıntılı duruma geçiş.

Seviyeler arası geçişlerde durum kaybı ve tutarsızlık önlenmelidir. Simülasyon zamanı, son işlenme zamanı ve uygulanmamış zaman aralığı açıkça izlenmelidir. Özet simülasyonun hangi olayları yaklaşık hesaplayacağı ve hangilerini kesin işleyeceği ilgili sistemlerin tasarımında belirlenecektir.

## 7. Görsel altyapının paralel geliştirilmesi

Görsel altyapı, simülasyonla paralel geliştirilecektir; ancak başlangıçtaki amacı oynanabilir sunum değil, teknik doğrulamadır.

İlk görsel hedefler:

- üretilmiş kıta ve bölge sınırlarını göstermek,
- yükseklik ve biyom verisini renklerle görselleştirmek,
- bölge/chunk yükleme durumunu göstermek,
- simülasyon ayrıntı seviyelerini göstermek,
- canlı ve kaynak popülasyonlarını debug katmanlarıyla izlemek,
- performans ve bellek ölçümlerini görünür kılmak.

Görsel sistemin seçilecek grafik API'si ve renderer tasarımı ayrı teknik prototiplerle doğrulanacaktır. Grafik API'si bu belgeyle kesinleştirilmemiştir.

## 8. Determinizm, performans ve ölçek

- Aynı sürüm, aynı üretim girdileri ve aynı seed için dünya üretimi tekrarlanabilir olmalıdır.
- Rastgelelik kaynakları merkezi ve seed yönetimli olmalıdır.
- Simülasyon adımları render FPS değerinden bağımsız olmalıdır.
- Uzak alanlar gereksiz yere yüksek ayrıntıda işlenmemelidir.
- Bellek kullanımı bölgesel yükleme ve boşaltma stratejileriyle kontrol edilmelidir.
- Performans optimizasyonları ölçüme dayanmalıdır.
- Çok iş parçacıklı çalışma, veri sahipliği ve deterministik sonuçlar tanımlanmadan gelişigüzel eklenmemelidir.

## 9. Test ve doğrulama yaklaşımı

Her modül için uygun seviyede test yazılır:

- birim testleri,
- modül sözleşme testleri,
- entegrasyon testleri,
- deterministik üretim testleri,
- uzun süreli simülasyon testleri,
- performans ve bellek ölçümleri,
- görsel debug kabul kontrolleri.

Otomatik test başarısı ile uygulama üzerinde manuel kabul ayrı raporlanır. Henüz yapılmamış manuel testler başarılı kabul edilmez.

## 10. Kapsam dışı olanlar

İlk dünya temeli aşamalarında aşağıdakiler öncelikli değildir:

- ana menü ve kullanıcı hesabı,
- nihai karakter modeli ve animasyonlar,
- savaş ve görev sunum arayüzleri,
- nihai sanat varlıkları,
- erken optimizasyon adına ölçülmemiş karmaşık sistemler.

Bu özellikler ihtiyaç ve mimari hazır olduğunda ilgili aşamalarda ele alınacaktır.

## 11. Aşama 0 çıkış koşulları

Aşama 0 şu koşullar sağlandığında tamamlanmış sayılır:

1. Mimari katmanlar ve sorumlulukları belgelenmiş olmalı.
2. Bağımlılık yönleri ve yasaklar belgelenmiş olmalı.
3. Teknik araç ve standartlar onaylanmış olmalı.
4. Dünya geometrisi, hibrit simülasyon ve paralel görsel geliştirme kararları kaydedilmiş olmalı.
5. Açık teknik kararlar listelenmiş olmalı.
6. İlk uygulama aşamasının kapsamı ve kabul ölçütleri belirlenmiş olmalı.
7. Belgeler Git üzerinde sürümlenmiş olmalı.
