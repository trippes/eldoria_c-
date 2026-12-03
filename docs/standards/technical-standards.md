# Eldoria — Teknik Standartlar

- Durum: Güncel teknik standart; araçların CI zorunluluğu ayrıca etkinleştirilene kadar kural tanımıdır
- Sürüm: 0.2
- Ana dil: C++20

Bu belge, Eldoria kaynak kodunun yazım, derleme, test ve bağımlılık yönetimi için başlangıç standartlarını tanımlar. Araç sürümleri kurulum ve CI aşamasında doğrulanıp sabitlenecektir.

## 1. Dil ve derleyici

- Ana dil standardı C++20 olacaktır.
- Derleyici olarak GCC, geliştirme ortamı olarak MSYS2 UCRT64 tercih edilir.
- Derleyici sürümü ve hedef mimari CI yapılandırmasında açıkça belirtilecektir.
- Derleyiciye özel uzantılar, gerekçesi belgelenmeden kullanılmayacaktır.
- Uyarılar mümkün olduğunca açık tutulacak; uyarılar sessizce bastırılmayacaktır.
- C++ standardı veya derleyici sürümü yükseltmeleri ayrı ve testli değişiklikler olacaktır.

## 2. IDE ve geliştirme ortamı

- VS Code önerilen editördür.
- C/C++ uzantısı, CMake Tools ve CMake Language Support kullanılabilir.
- Proje yapılandırması editörün kişisel ayarlarına bağımlı olmayacaktır.
- Gerekli ayarlar ve derleme komutları depo içinde belgelenmelidir.
- Yerel geliştirme ile CI aynı CMake hedeflerini kullanmalıdır.

## 3. Derleme sistemi

- CMake zorunlu derleme sistemi olacaktır.
- Ninja önerilen yerel build generator'ıdır.
- Derleme yapılandırması CMakePresets.json üzerinden paylaşılacaktır.
- Debug ve Release yapılandırmaları bulunacaktır.
- Üçüncü taraf bağımlılıklar mümkün olduğunca sürümlenmiş ve tekrarlanabilir şekilde yönetilecektir.
- Üretilen build klasörleri Git'e eklenmeyecektir.

## 4. Kod düzeni

- Başlık dosyaları `.hpp`, uygulama dosyaları `.cpp` uzantısı kullanır.
- Namespace isimleri küçük harfli ve proje alanına özgü olacaktır; önerilen kök namespace `eldoria`.
- Tür, fonksiyon ve değişken adları tutarlı bir adlandırma standardına uyacaktır.
- Genel arayüzler küçük tutulur; uygulama ayrıntıları mümkün olduğunca kaynak dosyalarında kalır.
- Her modülün açık bir public API sınırı bulunur.
- Global değiştirilebilir durumdan kaçınılır.
- Sahiplik ve yaşam süresi açık olmalıdır; gereksiz raw owning pointer kullanılmaz.
- Hata durumları açıkça temsil edilir; sessiz hata yutulmaz.
- Kod yorumları ne yaptığını tekrarlamak yerine neden önemli bir karar alındığını açıklar.

Ayrıntılı biçimlendirme kuralları `.clang-format` dosyasında sabitlenmelidir. Bu belgenin güncellendiği tarihte `clang-format` için CI üzerinde zorunlu, otomatik bir biçimlendirme kapısı doğrulanmış değildir; kuralın seçilmiş olması kontrolün etkin olduğu anlamına gelmez.

## 5. Kod kalitesi

- `clang-format`, C++ kaynak biçimlendirme aracı olarak seçilmiştir.
- `clang-tidy`, statik analiz aracı olarak seçilmiştir.
- **Etkinlik durumu:** Bu iki araç için depoda zorunlu CI kontrolü veya PR'ı başarısız kılan doğrulanmış bir kalite kapısı henüz tanımlanmış değildir. Dolayısıyla şu an için bunlar seçilmiş araçlar ve hedeflenen standartlardır; otomatik olarak uygulanan kontroller değildir.
- `.clang-format` ve `.clang-tidy` yapılandırmaları, araç sürümleri ve analiz kapsamı doğrulanıp CI iş akışına bağlanana kadar kontrolün etkin olduğu ileri sürülmemelidir.
- Kontrol etkinleştirildiğinde `clang-format` doğrulama kipinde çalışmalı; biçim farkı varsa CI başarısız olmalıdır. CI kaynak dosyalarını otomatik biçimlendirip değiştirmemelidir.
- `clang-tidy`, CMake tarafından derleme veritabanı üretilen belirlenmiş C++ hedeflerinde çalışmalı; yapılandırma ve derleyici seçenekleri yerel/CI ortamında tutarlı olmalıdır. İlk etkinleştirmede kapsam ve uyarı politikası açıkça belgelenmelidir.
- Derleyici uyarıları ve statik analiz bulguları düzenli olarak ele alınacaktır.
- Otomatik düzeltmeler gözden geçirilmeden topluca uygulanmayacaktır.
- Bir teknik borç bilinçli olarak erteleniyorsa gerekçesi kaydedilecektir.

## 6. Test standardı

- Catch2 önerilen C++ test çatısıdır.
- Testler `tests/` altında modül yapısını izler.
- Test edilebilir mantık pencere veya grafik bağlamı gerektirmemelidir.
- Deterministik algoritmalar için sabit seed'li testler yazılır.
- Rastgele testler başarısız olduğunda seed ve girdiler raporlanabilir olmalıdır.
- Her hata düzeltmesi mümkünse hatayı yeniden üreten regresyon testi içermelidir.
- Birim, entegrasyon, uzun süreli simülasyon ve performans testleri birbirinden ayrılmalıdır.

## 7. Git ve GitHub

- `main` kararlı ve korunmuş dal olarak tutulacaktır.
- Geliştirme, adlandırılmış özellik veya çalışma dallarında yapılacaktır.
- Mimari kararlar ve teknik standartlar kodla birlikte sürümlenir.
- Commit mesajları yapılan değişikliği açıkça ifade eder.
- Büyük mimari değişiklikler Architecture Decision Record (ADR) ile belgelenir.
- Derleme çıktıları, geçici dosyalar ve kişisel IDE ayarları depoya eklenmez.
- Bir aşama, test sonuçları ve kabul ölçütleri kaydedilmeden tamamlandı sayılmaz.

## 8. Bağımlılık politikası

Yeni bir üçüncü taraf kütüphane eklenmeden önce:

1. İhtiyaç ve kullanım alanı açıklanır.
2. Lisans ve bakım durumu incelenir.
3. Platform ve derleyici uyumluluğu doğrulanır.
4. Projeye getirdiği boyut ve bağımlılık zinciri değerlendirilir.
5. Mümkünse küçük bir teknik prototip yapılır.
6. Sürümü sabitlenir ve ekleme gerekçesi belgelenir.

Başlangıç teknoloji adayları:

| Araç | Rol | Durum |
|---|---|---|
| GCC / MSYS2 UCRT64 | C++ derleyici ve Windows araç zinciri | Tercih |
| CMake | Derleme tanımı | Seçildi |
| Ninja | Build generator | Önerilen |
| SDL3 | Pencere, giriş ve platform katmanı | Seçildi; ilk görsel prototipte |
| Catch2 | Otomatik test | Seçildi |
| clang-format | Biçimlendirme | Seçildi; CI zorunlu kontrolü henüz etkin değil |
| clang-tidy | Statik analiz | Seçildi; CI zorunlu kontrolü henüz etkin değil |
| nlohmann/json | JSON okuma/yazma | Aday; ihtiyaçta eklenecek |
| SQLite | Kalıcı yapılandırılmış veri | Aday; kayıt tasarımında değerlendirilecek |
| Tracy | Performans profilleme | Aday; performans aşamasında |
| Vulkan | Grafik API'si | Henüz seçilmedi; teknik prototip sonrası karar |

## 9. Veri ve kayıt ilkeleri

- Dünya üretim tohumu, üretim sürümü ve yapılandırma bilgileri kaydedilebilir olmalıdır.
- Prosedürel temel veri ile sonradan değişen dünya durumu ayrılmalıdır.
- Kalıcı veri biçimleri sürüm bilgisi taşımalıdır.
- Bozuk veya uyumsuz kayıtlar açık hata üretmelidir.
- JSON ilk aşamada insan tarafından okunabilir yapılandırma ve test verileri için kullanılabilir; yüksek hacimli simülasyon verisinin tamamı JSON'a zorlanmaz.
- SQLite ancak erişim, sorgu ve kayıt gereksinimleri netleştiğinde eklenir.

## 10. Performans ve eşzamanlılık

- Önce ölç, sonra optimize et ilkesi uygulanır.
- Simülasyon zaman adımı render kare hızından bağımsızdır.
- İş parçacıkları, veri sahipliği ve senkronizasyon sözleşmeleri tanımlanmadan eklenmez.
- Determinizmi bozabilecek eşzamanlı rastgele sayı üretimi kontrol altında tutulur.
- Profil sonuçları olmadan karmaşık bellek havuzları veya özel allocator'lar yazılmaz.

## 11. CI kalite kapısı

### 11.1 Mevcut doğrulanmış durum

Bu teknik standart güncellenirken `docs/foundation` dalında `.github/workflows/` altında CI iş akışı bulunmamaktadır. Bu nedenle bu dal üzerinden GitHub Actions'ta çalışan, zorunlu veya PR sonucunu başarısız kılan bir `clang-format` ya da `clang-tidy` kontrolü doğrulanamamıştır. Başka geliştirme dallarındaki iş akışlarının varlığı veya etkinliği bu belge üzerinden varsayılmaz.

**Sonuç:** `clang-format` ve `clang-tidy` seçilmiş araçlardır; CI kalite kapıları henüz etkin değildir. Yerel olarak çalıştırılmaları da CI'da zorunlu kontrol bulunduğu anlamına gelmez.

### 11.2 Etkinleştirme için gereken kabul koşulları

Bir kontrol ancak aşağıdaki koşullar sağlandığında etkin kabul edilir:

1. Sürümleri CI ortamında açıkça sabitlenmiş veya doğrulanmış olmalıdır.
2. Yapılandırma dosyaları (`.clang-format`, `.clang-tidy`) depoda bulunmalı ve kapsamları belgelenmelidir.
3. `clang-format` doğrulama kipinde tüm kapsamdaki C++ dosyalarını denetlemeli; biçim farkı CI başarısızlığı üretmelidir.
4. `clang-tidy`, derleme veritabanı üzerinden belirlenmiş hedefleri analiz etmeli; seçilen check set'i ve hata politikası belgelenmelidir.
5. GitHub Actions iş akışı ilgili PR/push olaylarında bu kontrolleri çalıştırmalı ve başarısızlıkları görünür kılmalıdır.
6. Kontroller temiz bir checkout üzerinde tekrarlanabilir olmalıdır.

İlk CI kalite hattı ayrıca CMake yapılandırması, Debug/Release derlemeleri ve otomatik testleri kapsamalıdır. Bu maddeler hedeflenen kabul kapsamıdır; iş akışı ve başarılı CI çalışmasıyla kanıtlanana kadar etkin özellik olarak sunulamaz.


## 12. Zaman ve simülasyon zamanlaması standardı

Zaman altyapısı, Eldoria'nın dünya simülasyonunun temel sözleşmesidir.

### 12.1 Türler ve sahiplik

- Dünya tick türü `std::uint64_t` tabanlı `WorldTick` olarak tanımlanır.
- Tick ekleme, süre çarpımı ve hedef tick hesaplamalarında taşma kontrolü zorunludur.
- `WorldClock` tek oturumun tek zaman otoritesidir. Global değiştirilebilir sayaç veya sistem başına bağımsız oyun saati oluşturulmaz.
- Dünya saatini yalnızca yetkili simülasyon yürütücüsü ilerletir. Diğer modüller saat değerini salt okunur sözleşmeyle kullanır.
- Aksiyon süreleri ve zamanlanmış olaylar WorldTick cinsinden ifade edilir.

### 12.2 Sabit zaman adımı

- Normal simülasyon hedefi 60 tick/saniyedir; bir simülasyon tick'i 1/60 saniyelik gerçek zaman birikimine karşılık gelir.
- Gerçek zaman ölçümü monoton saatten yapılır; sistem duvar saati, saat dilimi veya kullanıcı takvim değişikliklerinden etkilenmemelidir.
- SDL3 platform adaptöründe `SDL_GetPerformanceCounter()` ve `SDL_GetPerformanceFrequency()` yüksek çözünürlüklü sayaç çifti olarak kullanılabilir. Sayaç farkı frekansa bölünerek saniyeye dönüştürülür.
- SDL3 API'si Platform katmanında kalır. Core, World ve Simulation SDL başlıklarına veya SDL türlerine bağımlı olamaz.
- Gerçek süre biriktiricisi kayan nokta yuvarlama hatasını kontrol altında tutacak tamsayı/rasyonel temsile ve kalıntı korumaya sahip olmalıdır.
- Render kare döngüsü sıfır, bir veya birden fazla sabit simülasyon adımı çalıştırabilir. Render FPS'si dünya tick sayısını belirlemez.
- Birikmiş süre politikası **carry**'dir. Geride kalan süre silinmez veya sessizce atlanmaz. Kare başına adım bütçesi uygulanırsa kalan borç sonraki karelere taşınır.
- Pause sırasında simülasyon adımları ve WorldClock ilerlemez. UI/platform olayları çalışmaya devam edebilir.
- Uygulama kapalıyken offline simülasyon ilerlemesi yapılmaz.

### 12.3 Takvim ve zaman atlaması

- Takvim tanımı World Definition verisidir ve sürümlenir. World Instance kullandığı takvim tanımına referans verir.
- WorldClock tick değerini tarih alanlarına dönüştürmez; bu dönüşüm WorldCalendar sorumluluğudur.
- Genel 2x/4x gibi zaman hızlandırma özelliği yoktur.
- Zaman atlaması hedef tick hesaplar; aradaki dünya olaylarını ve sistem aralıklarını işlemeden saati doğrudan hedefe yazamaz.
- Zaman atlaması normal akışla aynı dünya simülasyon kurallarını kullanır.
- Kesilme politikası critical'dır: yalnızca oyuncuyu doğrudan ilgilendiren/müdahale gerektiren kritik olaylar atlamayı keser.
- Olaylar kararlı sıralama anahtarı ve tek-seferlik işlenme güvencesi taşımalıdır.

### 12.4 Aksiyon süreleri

- Oyuncu ve NPC aynı ActionSystem sözleşmesini kullanır.
- Aksiyonlar dünya saatini artırmaz; ortak WorldClock üzerinden geçen süreye göre ilerler.
- Sabit süreli aksiyonlar başlangıç ve hedef bitiş tick'i tutabilir.
- Değişken hızlı faaliyetler iş gücü, kaynak, koşul veya başka girdilere göre geçen tick aralığını işler.
- Sürekli hareket, her adımda global saate süre ekleyen komut modeliyle uygulanmaz.
- Aksiyon durumları ve bekleyen olaylar Save Game içinde sürümlü biçimde korunur.

### 12.5 Test zorunlulukları

- 60 gerçek saniye → 3.600 tick dönüşümü.
- Farklı render FPS değerlerinde zaman doğruluğu.
- Carry altında birikmiş sürenin kaybolmaması.
- Pause ve uygulama kapalıyken dünya zamanının ilerlememesi.
- Tick ve süre çarpımlarında taşma sınırları.
- Aksiyonun hedef tick'te yalnızca bir kez tamamlanması.
- Aynı tick olaylarının deterministik sırası.
- Zaman atlamasında olayların korunması ve critical kesilme.
- Farklı World Definition takvimleri ve bağımsız World Instance saatleri.
- Save/load sonrasında aksiyon ve olay durumlarının korunması.

Ayrıntılı mimari karar ve kabul ölçütleri: [ADR-0005: Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md).

## 13. Context7 ile doğrulanan araç kullanımı

Kütüphane API'leri uygulanmadan önce güncel resmi dokümantasyonla doğrulanır. 2026-11-29 tarihli Aşama 0 incelemesinde Context7 üzerinden şu dokümantasyonlar incelenmiştir:

- SDL Wiki: `SDL_GetPerformanceCounter` ve `SDL_GetPerformanceFrequency`. Sayaç değeri tek başına süre değildir; iki sayaç değeri arasındaki fark, frekansa bölünerek saniyeye çevrilir. SDL belgeleri hassas zaman ölçümünde düşük çözünürlüklü `SDL_GetTicks` yerine yüksek çözünürlüklü sayaç veya `SDL_GetTicksNS` kullanımını önerir.
- CMake resmi belgeleri: `CMakePresets.json` kaynak kontrolünde paylaşılabilir proje yapılandırması, `CMakeUserPresets.json` ise kişisel yerel ayarlar içindir. Preset'ler yapılandırma seçeneklerini ve build dizinini tekrarlanabilir kılar.
- Catch2 resmi belgeleri: Catch2 v3, CMake hedefleriyle entegre edilebilir; `catch_discover_tests` testleri CTest'e kaydeder. Catch2 sürümü proje bağımlılığı olarak sabitlenmeli, ancak gerçek araç zinciriyle doğrulanmadan varsayımsal sürüm zorunlu kılınmamalıdır.

Kaynaklar:
- https://wiki.libsdl.org/SDL3/SDL_GetPerformanceCounter
- https://wiki.libsdl.org/SDL3/SDL_GetPerformanceFrequency
- https://wiki.libsdl.org/SDL3/FAQDevelopment
- https://cmake.org/cmake/help/latest/guide/tutorial/Configuration%20and%20Cache%20Variables.html
- https://cmake.org/cmake/help/latest/command/cmake_minimum_required.html
- https://github.com/catchorg/Catch2/blob/devel/docs/cmake-integration.md

Bu inceleme API ve entegrasyon yaklaşımını destekler; derleyici, SDL3, CMake veya Catch2 sürümlerinin yerel MSYS2 UCRT64 ortamında kurulduğu ya da CI'da doğrulandığı anlamına gelmez.


## 14. CMake, SDL3 ve Catch2 uygulama sözleşmeleri

Bu bölüm Context7 üzerinden incelenen güncel proje dokümantasyonuna dayanır. Araçların kesin sürümleri, gerçek MSYS2 UCRT64 kurulumu ve CI üzerinde doğrulandıktan sonra ayrıca sabitlenecektir.

### 14.1 CMake proje yapılandırması

- Depoda paylaşılması gereken yapılandırma `CMakePresets.json` içinde tutulur.
- `CMakeUserPresets.json` geliştiricinin makinesine özgü yerel ayarlar içindir ve Git'e eklenmez.
- En azından Debug ve Release configure/build preset'leri sağlanır.
- Test çalıştırma için test preset'i tanımlanır; CI yerel geliştirmeyle aynı preset ve hedefleri kullanır.
- Preset'ler `binaryDir` değerini kaynak dizininden ayrı bir `build/` altına yönlendirir.
- C++ standardı hedeflerde açıkça C++20 olarak belirtilir. Derleyici uzantıları kapatılır ve standardın zorunlu olduğu belirtilir.
- Üçüncü taraf kütüphaneler hedef bazında bağlanır; küresel include/link ayarlarından kaçınılır.
- Proje yapılandırması kullanıcıya özel VS Code ayarlarına veya elle tanımlanmış ortam değişkenlerine bağımlı olmamalıdır.
- CMake'in asgari sürümü, kullanılan preset şeması ve komutları CI'da doğrulanan sürüme göre ilan edilir; doğrulanmamış sürüm numarası mimari belgede kesinleştirilmez.

Örnek hedef ilkeleri (tam proje dosyası değil):

```cmake
cmake_minimum_required(VERSION <validated-version>)
project(eldoria LANGUAGES CXX)

add_library(eldoria_core)
target_compile_features(eldoria_core PUBLIC cxx_std_20)
set_target_properties(eldoria_core PROPERTIES
    CXX_EXTENSIONS OFF
)
```

### 14.2 SDL3 platform adaptörü

- SDL3 yalnızca Platform/Infrastructure katmanında kullanılır.
- İlk kullanım alanları pencere, giriş, platform olayları ve monoton yüksek çözünürlüklü zaman ölçümüdür.
- `SDL_GetPerformanceCounter()` mevcut yüksek çözünürlüklü sayaç değerini verir.
- `SDL_GetPerformanceFrequency()` sayaç frekansını (saniyedeki sayaç birimi) verir.
- İki sayaç örneği arasındaki fark, frekansa bölünerek geçen gerçek saniyeye çevrilir.
- SDL Wiki bu API'leri SDL 3.2.0'dan itibaren kullanılabilir olarak belirtir.
- SDL sayaç değerleri mutlak tarih/saat değildir; yalnızca aynı sayaç kaynağındaki örneklerin farkı anlamlıdır.
- Simülasyonun testleri SDL başlatılmasını gerektirmemelidir. Zaman kaynağı arayüz arkasında soyutlanır; testlerde kontrollü/sahte saat sağlanabilir.
- Zamanlama doğruluğu için `SDL_Delay` veya görüntü kare hızına güvenilmez. Bekleme/pacing ayrı bir uygulama ayrıntısıdır; zamanın otoritesi yüksek çözünürlüklü sayaçtan ölçülen geçen süredir.

### 14.3 Catch2 ve CTest

- Catch2 v3 kullanılacaksa bağımlılık sürümü sabitlenir; hareketli `devel` dalı doğrudan bağımlılık olarak kullanılmaz.
- Catch2 CMake hedefi test executable'ına hedef bazında bağlanır.
- `include(CTest)`, `include(Catch)` ve `catch_discover_tests(<target>)` ile Catch2 testleri CTest tarafından keşfedilip çalıştırılabilir.
- Testler birim, modül entegrasyonu, uzun süreli simülasyon ve performans kategorilerine ayrılır.
- Deterministik simülasyon testleri sabit başlangıç durumu, sabit seed, kontrollü WorldTick ve kontrollü olay sırası kullanır.
- Zaman testleri gerçek bekleme/sleep'e dayanmamalıdır; sahte saat veya doğrudan simülasyon adımı enjeksiyonu kullanmalıdır.
- Gerçek zaman adaptörünün entegrasyon testi ayrı tutulur; duvar saati gecikmeleri birim testlerinin sonucunu etkilememelidir.
- Zaman atlaması testleri olayların sırasını, tek kez işlenmesini, kritik kesilmeyi ve kayıt/yükleme devamlılığını doğrulamalıdır.

### 14.4 Bağımlılık sürümleme ve doğrulama

Context7 belgeleri API kullanımını ve entegrasyon yöntemlerini doğrulamak için kullanılır; tek başına kurulu paket veya yerel derleme kanıtı değildir. Bağımlılık sürümü ancak:
1. hedef işletim sistemi ve derleyiciyle kurulabildiğinde,
2. temiz CMake yapılandırması ve derlemesi geçtiğinde,
3. test hedefleri çalıştığında,
4. CI aynı sürüm ve yapılandırmayı doğruladığında
proje standardında sabitlenmiş kabul edilir.

İncelenen resmi kaynaklar:
- SDL3 Performance Counter: https://wiki.libsdl.org/SDL3/SDL_GetPerformanceCounter
- SDL3 Performance Frequency: https://wiki.libsdl.org/SDL3/SDL_GetPerformanceFrequency
- SDL3 Timing FAQ: https://wiki.libsdl.org/SDL3/FAQDevelopment
- CMake Presets: https://cmake.org/cmake/help/latest/guide/tutorial/Configuration%20and%20Cache%20Variables.html
- CMake minimum version: https://cmake.org/cmake/help/latest/command/cmake_minimum_required.html
- Catch2 CMake integration: https://github.com/catchorg/Catch2/blob/devel/docs/cmake-integration.md


## 15. Dünya zamanı çekirdeği — uygulama kapısı

Dünya zamanı çekirdeğinin ayrıntılı yürütme, hata/commit, deterministik sıralama, olay, zaman atlaması, kayıt/yükleme ve aşamalı kabul sözleşmesi [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md) belgesinde tanımlanır. Bu tasarım ADR-0005'i ayrıntılandırır; çelişki halinde ADR'nin kabul edilmiş temel kararları (60 Hz, carry, critical, tek WorldClock, SDL3 bağımsız çekirdek) korunur.

İlk uygulama aşaması tick pipeline ve Runtime/WorldClock commit sınırıyla sınırlıdır. Diğer oyun sistemleri, bu aşamanın otomatik testleri ve Windows/Linux CI kabul kapısı geçilmeden başlatılmaz.


## 16. Deterministik simülasyon uygulama standardı

- Deterministik sistem sırası (phase ordinal, signed priority, stable ASCII ID) ile belirlenir. Sistem kimliği pipeline genelinde benzersizdir; kayıt sırası ve bellek adresi sıralama girdisi değildir.
- Tick çalışırken sistem kayıt listesi değiştirilemez; ilk simülasyon sürümü tek iş parçacıklıdır.
- Zamanlanmış olay sıralama değeri (scheduled_tick:uint64, priority:int32, stable_sequence:uint64) şeklindedir. Tam anahtar çakışmaları reddedilir; sequence uint64 sarılmasına izin verilmez.
- Simülasyon rastgeleliği algoritma ve sürüm adıyla sabitlenmiş, açık durum taşıyan deterministik akışlardan gelir. std::random_device, sistem saati ve platforma göre değişebilen standart dağılım uygulamaları simülasyon sonucu üretmek için kullanılmaz.
- Platformlar arası tekrar üretilebilir RNG, sabit genişlikli unsigned tamsayı aritmetiği ve açıkça tanımlanmış seed/stream kuralları kullanır.
- Durum özetleri alan alan kanonik biçimde oluşturulur. Nesne belleği, padding, pointer, native byte sırası ve sırasız koleksiyon iterasyonuna güvenilmez. Tamsayı byte sırası algoritma sözleşmesinde belirtilir.
- Hash özeti kalıcı kimlik veya kriptografik güvenlik aracı değildir; yalnızca açıkça kapsama alınmış simülasyon alanlarının karşılaştırmasıdır.
- Tekrar oynatma testleri iki bağımsız yürütmeyi karşılaştırmalı; sabit seed, kontrollü tick ve girdiler kullanmalı, sleep veya duvar saatine dayanmamalıdır.
- Deterministik algoritmaların sürümü ve test vektörleri değişiklik yönetimine tabidir. Algoritma sürümünü değiştirmek tekrar oynatma uyumluluğunu etkileyen mimari değişikliktir.

### 16.1 Zamanlanmış olay sistemi (Aşama 4)

- Olay kimliği (EventId) ve kararlı sıralama numarası (stable_sequence) ayrı alanlardır.
- Olay sırası yalnızca (scheduled_tick, priority, stable_sequence) ile belirlenir.
- EventId ve sequence üreticileri uint64_t taşmasında açık hata verir; wraparound yasaktır.
- Olay payload'ı şema sürümü taşır. Bu aşamada payload serialization/persistence kapsam dışıdır.
- Olay yaşam döngüsü Pending → Claimed → Completed'tır. İptal yalnızca Pending için, tamamlanma yalnızca Claimed için mümkündür.
- Aynı tick'te Due-events fazında veya Due-events tamamlandıktan sonra Post-simulation events başlamadan önce oluşturulan olaylar Post-simulation events fazına ayrılır. Post fazında aynı tick'e yeni olay reddedilir.
- Geçmiş tick'e planlama reddedilir; gelecek tick'e planlama kabul edilir.
- Handler tür kimlikleri kararlı ASCII tanımlayıcılarıdır; duplicate handler kayıtları hata verir.
- Handler sırası olay sıralı listesi üzerinden yürütülür; unordered container iterasyonu yürütme sırası olamaz.
- pending_events() yalnızca Pending kayıtların değer kopyasını kanonik olay sırasıyla sunar; deterministik state hash/replay karşılaştırması bekleyen gelecek olayları da kapsamalıdır.
- Tick transaction'ı scheduler ve dünya değişikliklerinin checkpoint/rollback sınırını birlikte tanımlamalıdır. Commit hatası fail-stop davranışını korur.
- Scheduler ilk sürümde tek iş parçacıklıdır; eşzamanlı schedule/cancel/dispatch desteklenmez.


### 16.2 Pipeline and event transaction boundary

- Scheduled events execute through the existing fixed seven-phase SimulationPipeline; they do not create a parallel tick loop.
- The pipeline invokes a rollback hook for phase/system evaluation failures. A transactional event pipeline restores its scheduler checkpoint through a no-throw swap.
- Events are not marked Completed until the world commit callback succeeds.
- Commit failure is fail-stop and does not auto-retry. The failed pipeline retains a pre-tick scheduler checkpoint for explicit recovery after world-state reconciliation.
- Event handlers and simulation systems must stage mutations; the scheduler checkpoint cannot reverse arbitrary external side effects.
