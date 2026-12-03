# Aşama 4 — Prosedürel Üretim Çekirdeği: Çalışma Planı

- Durum: PLAN TARİHSEL REFERANS — Aşama 4 uygulandı ve kabul edildi. Gerçekleşen kapsam/kanıt için [uygulama kaydı](procedural-generation-core-implementation.md) ve [yol haritası](../roadmap/development-roadmap.md) esas alınır.
- Hedef uygulama dalı: `feature/procedural-generation-core`
- Planın tutulduğu dal: `docs/foundation`
- Yol haritası: [Geliştirme Yol Haritası](../roadmap/development-roadmap.md), Aşama 4
- İlgili mimari belgeler: [Core Foundation](core-foundation.md), [Bölgesel Dünya Koordinatları ve Adresleme](regional-world-addressing.md)
- Bağlayıcı geliştirme yönetişimi: [ADR-0006](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)

## 1. Amaç

Aşama 4'ün amacı, mevcut Core Foundation ve World Foundation altyapısını yeniden yazmadan, aynı üretim girdileriyle aynı dünya üretim sonucunu verebilen bağımsız, sürümlenebilir ve test edilebilir bir prosedürel üretim çekirdeği oluşturmaktır.

Bu aşama üretim mekanizmasının altyapısını kurar. Kıta şekilleri, dağ sıraları, deniz-kara dağılımı, iklim, biyom, ekoloji veya yerleşim algoritmalarını uygulamaz. Bunlar sonraki yol haritası aşamalarının konusudur.

Aşama, tek ve bütünlüklü bir geliştirme çalışması olarak yürütülür. Bu plan bir alt aşama dizisi oluşturmaz; aşağıdaki başlıklar aynı aşamanın tasarım, uygulama ve kabul kapsamını açıklar.

## 2. Başlangıç durumu ve korunacak mevcut altyapı

Uygulama öncesi denetimde `feature/procedural-generation-core` dalında aşağıdaki mevcut altyapı tespit edilmiştir:

- C++20, CMake 3.25+, Ninja ve Catch2 v3 tabanlı proje/test altyapısı.
- `eldoria::core`: güçlü kimlikler, sayısal güvenlik yardımcıları, temel matematik, Result/Error/Diagnostic sözleşmeleri ve deterministik RNG.
- `core::random::DeterministicRng`: `pcg32-xsh-rr-v1`, 64 bit seed ve stream kimliği, devam durumu, bounded rejection sampling.
- `eldoria::world`: World/Continent/GeographicRegion/LocalArea/Chunk kimlikleri, coğrafi kayıtlar, ebeveyn-çocuk doğrulamaları, sonlu dünya sınırları, grid/chunk adresleme ve komşuluk sözleşmeleri.
- Bağımsız Catch2 test hedefleri ve Debug/Release CMake preset'leri.

Bu aşamada mevcut API'ler yalnızca açık bir uyumsuzluk veya doğrulanmış hata bulunursa ve gerekçesi belgelenirse değiştirilebilir. Çalışan Core, World veya zaman çekirdeği altyapısı sırf yeni modülün tasarımını kolaylaştırmak için yeniden yazılmayacaktır.

### 2.1. Mevcut dosyalarla ilgili başlangıç referansları

- `include/eldoria/core/random/deterministic_rng.hpp`
- `include/eldoria/core/strong_id.hpp`
- `include/eldoria/world/geography_ids.hpp`
- World coğrafi kayıtları, grid koordinatları ve bounds başlıkları
- Kök `CMakeLists.txt`, `CMakePresets.json`, `.github/workflows/cpp-ci.yml`

Uygulama sırasında gerçek dal içeriği ve dosya adları yeniden doğrulanmalıdır; bu liste dosya taşıma veya yeniden adlandırma talimatı değildir.

## 3. Mimari sınırlar ve bağımlılık yönü

Yeni üretim modülü `eldoria::generation` adıyla, mevcut katmanların üzerinde konumlandırılmalıdır.

Bağımlılık yönü:

```
eldoria::core
      ↑
eldoria::world
      ↑
eldoria::generation
```

Bu şema izin verilen bağımlılık yönünü ifade eder: Generation, World ve Core sözleşmelerini kullanabilir; World ve Core, Generation'a bağımlı olamaz.

Generation aşağıdakilere bağımlı olmamalıdır:

- `SimulationRuntime`, `WorldClock`, Scheduler veya ActionSystem;
- App, renderer, SDL veya platform API'leri;
- dosya sistemi, ağ veya kullanıcı arayüzü gibi çevresel servisler.

Üretim çekirdeği saf ve denetlenebilir girdiler/çıktılar üzerinden çalışmalıdır. Üretim sırasında dünya zamanını ilerletmemeli, simülasyon tick'i üretmemeli veya canlı dünya davranışını yürütmemelidir.

## 4. Tasarlanacak sözleşmeler

### 4.1. Dünya seed'i ve alt seed politikası

Üretim girdisinin açık, sabit genişlikte ve kayda alınabilir bir dünya seed'i olmalıdır. Seed'in tek başına RNG nesnesinin mevcut iç durumuyla karıştırılmaması gerekir.

Alt seed/akış kimlikleri, dünya seed'inden ve kararlı bir üretim alanı kimliğinden deterministik olarak türetilmelidir. Türetme sözleşmesi şu özellikleri sağlamalıdır:

- Aynı dünya seed'i, aynı üretim sürümü ve aynı alan kimliği aynı alt akış kimliğini üretir.
- Farklı üretim alanları birbirinden bağımsız akışlara sahip olabilir.
- Bir üretim aşamasının RNG tüketim miktarındaki değişiklik, başka bir aşamanın akışını kaydırmaz.
- Akış kimlikleri yürütme sırasına, thread sırasına, pointer/adres değerlerine veya kararsız container iterasyonuna bağlı olmaz.
- Seed türetme algoritması ve sürümü açıkça tanımlanır; mevcut PCG32 algoritmasının sürümüyle aynı kavram olarak ele alınmaz.

Mevcut `DeterministicRng` sınıfı sayı üretimi için kullanılmaya devam eder. Alt seed/stream kimliği türetme, gerekirse ayrı ve sürümlenmiş bir Generation sözleşmesi olmalıdır. PCG32 algoritması veya mevcut çıktı dizisi bu aşamada gerekçesiz değiştirilmemelidir.

### 4.2. Üretim yapılandırması

Üretim girdileri açık bir yapılandırma nesnesiyle temsil edilmelidir. En azından şu kavramlar birbirinden ayrılmalıdır:

- Dünya seed'i.
- Üretim yapılandırması ve yapılandırma sürümü.
- Üretim algoritması/generator sürümü.
- Üretim alanı veya hedef dünya tanımıyla ilgili doğrulanmış girdiler.

Yapılandırma doğrulaması üretim başlamadan önce yapılmalıdır. Geçersiz, desteklenmeyen veya birbiriyle çelişen girdiler açık hata/diagnostic sonucu üretmelidir; sessiz varsayılanlarla değiştirilmemelidir.

World Definition, Generation Configuration ve World Instance aynı nesneye dönüştürülmemelidir:

- World Definition, adresleme ve dünya sınırları gibi dünya tanımını taşır.
- Generation Configuration, bu tanımdan üretilecek içeriğin nasıl üretileceğini belirler.
- World Instance, üretim sonucunda oluşturulan ve daha sonra simüle edilecek dünya örneğidir.

Bu ayrım, yol haritasında belirtilen bağımsız prosedürel dünya, ortak/sabit dünya tanımı ve önceden hazırlanmış senaryo başlangıçlarını desteklemek için korunmalıdır. Çok oyunculu ortak canlı dünya bu aşamanın kapsamı değildir.

### 4.3. Üretim aşaması arayüzü

Üretim aşamaları ortak ve açık bir sözleşmeye uymalıdır. Sözleşme en azından şunları tanımlamalıdır:

- Kararlı aşama kimliği.
- Açıkça bildirilen bağımlılıklar.
- Gerekli girdi ve üretilen çıktı sözleşmesi.
- Seed/alt akış erişimi.
- Yapılandırma erişimi.
- Hata ve diagnostic davranışı.

Aşamalar gizli global RNG, global mutable state, zamana bağlı seed, dosya sistemi veya yürütme sırasına dayalı yan etki kullanmamalıdır.

Bir üretim aşamasının bağımsız test edilebilmesi için girdileri ve çıktıları kontrol edilebilir olmalıdır. Aşamalar birbirlerinin iç durumuna veya özel uygulama ayrıntılarına erişmemelidir.

### 4.4. Deterministik üretim grafiği

Üretim grafiği aşama kimlikleri ve açık bağımlılıklardan kurulmalıdır.

Grafik yürütücüsü:

- Bağımlılıkları doğrulamalı.
- Eksik bağımlılıkları ve yinelenen aşama kimliklerini reddetmeli.
- Döngüleri üretim başlamadan tespit etmeli.
- Geçerli grafiği kararlı ve deterministik bir topolojik sıraya dönüştürmeli.
- Aynı grafik ve girdiler için aynı yürütme sırasını vermeli.
- Bir aşamanın başarısızlığında sonraki bağımlı aşamaları çalıştırmamalı ve hatayı bağlamıyla raporlamalıdır.

Bağımsız düğümlerin paralel yürütülmesi bu aşamanın zorunlu hedefi değildir. İlk uygulama deterministik, tek iş parçacıklı yürütme ile sınırlandırılmalıdır. İleride paralelleştirme gerekirse sonuçların ve hata davranışının deterministik kalması ayrıca tasarlanmalıdır.

Generation grafiği, Simulation pipeline veya SimulationRuntime ile birleştirilmemelidir.

## 5. Önerilen modül ve dosya yerleşimi

Gerçek depodaki mevcut adlandırma düzenine uyarlanmak kaydıyla hedeflenen mantıksal yapı:

```
include/eldoria/generation/
    generation_seed.hpp
    generation_config.hpp
    generation_stage.hpp
    generation_graph.hpp
    generation_result.hpp

src/generation/
    generation_seed.cpp       # yalnızca gerekirse
    generation_config.cpp     # yalnızca gerekirse
    generation_graph.cpp     # yalnızca gerekirse

tests/generation/
    generation_seed_tests.cpp
    generation_config_tests.cpp
    generation_graph_tests.cpp
    generation_stage_tests.cpp
```

Bu liste kesin dosya sayısı veya her kavram için ayrı dosya zorunluluğu getirmez. Basit, header-only kalabilecek sözleşmeler gereksiz kaynak dosyalarına bölünmemelidir. Nihai yerleşim mevcut CMake ve kod organizasyonuyla uyumlu olmalıdır.

CMake tarafında Generation için ayrı ve bağımsız bir hedef/test hedefi oluşturulmalıdır. Hedef adları mevcut proje adlandırma standardıyla tutarlı seçilmelidir. Generation test hedefi Core/World dışı üst katmanlara veya App'e bağlanmamalıdır.

## 6. Hata, deterministiklik ve sürümleme kuralları

- Hatalar mevcut Core `Result`, `Error` ve `Diagnostic` sözleşmeleriyle uyumlu raporlanmalıdır.
- Seed, stream kimliği, generator sürümü, yapılandırma sürümü ve aşama kimliği açıkça gözlemlenebilir olmalıdır.
- Rastgele sayı tüketiminin gizli global sırası olmamalıdır.
- Deterministiklik yalnızca aynı makinede tesadüfen aynı sonucu almak şeklinde tanımlanmamalıdır; kullanılan tamsayı işlemleri, dönüşümler ve algoritma sözleşmeleri açık olmalıdır.
- Bu aşama için kayan nokta tabanlı coğrafi üretim algoritmaları henüz tanımlanmadığından, platformlar arası bit düzeyinde eşdeğerlik iddiası kanıt olmadan verilmemelidir.
- Üretim sürümü değiştiğinde eski sürüm kimliği sessizce yeni sürüm gibi yorumlanmamalıdır.
- Kayıt/yükleme entegrasyonunun kapsamı bu aşama değildir; ancak ileride kayda alınması gereken üretim metadata'sı bu tasarımda kaybolmamalıdır.

## 7. Test planı

### Seed ve RNG akışları

- Aynı seed ve aynı alan kimliği aynı türetilmiş akışı vermelidir.
- Farklı alan kimlikleri beklenen ayrışma sözleşmesini sağlamalıdır.
- Alanların oluşturulma veya yürütülme sırası bir alanın akışını değiştirmemelidir.
- PCG32 bilinen çıktı/continuation testleri ve mevcut Core RNG testleri geçmeye devam etmelidir.
- Geçersiz stream kimliği ve sınır durumları açıkça test edilmelidir.

### Yapılandırma

- Geçerli yapılandırmalar kabul edilmelidir.
- Geçersiz değerler ve desteklenmeyen sürümler reddedilmelidir.
- Varsayılan değerler varsa açıkça belgelenmeli ve deterministik olmalıdır.
- World Definition ile Generation Configuration sahiplik sınırları test edilmelidir.

### Üretim aşamaları ve grafik

- Her aşama kontrollü girdiyle bağımsız test edilmelidir.
- Geçerli bağımlılık grafiği deterministik sırada yürütülmelidir.
- Eksik bağımlılık, yinelenen kimlik ve döngü reddedilmelidir.
- Aynı girdilerle tekrar yürütme aynı aşama sırasını ve aynı gözlemlenebilir sonucu vermelidir.
- Bir aşamanın hatası doğru aşama kimliği ve hata bağlamıyla raporlanmalıdır.
- Başarısız bir bağımlılığın ardından bağımlı aşamalar çalıştırılmamalıdır.

### Regresyon ve CI

- Core ve World testleri değişikliklerden sonra geçmelidir.
- Mevcut zaman çekirdeği ve Simulation testleri regresyon amacıyla geçmelidir.
- Ubuntu Debug ve Release ile Windows MSYS2 UCRT64 Debug ve Release yapılandırmaları başarılı olmalıdır.
- Yeni Generation testleri dört zorunlu CI yapılandırmasında çalıştırılmalıdır.

## 8. CI ve geliştirme altyapısı notu

İncelenen prosedürel üretim dalındaki mevcut CI workflow tetikleyicileri `feature/world-time-core` dalına bağlı görünmektedir. Aşama 4 uygulama dalında push ve pull request doğrulamasının gerçekten tetiklenebilmesi için workflow branch filtreleri incelenmeli ve yeni dalı kapsayacak şekilde düzeltilmelidir.

Bu düzenleme dört zorunlu platform/yapılandırma kombinasyonunu kaldırmamalı veya gevşetmemelidir:

1. Ubuntu Debug
2. Ubuntu Release
3. Windows MSYS2 UCRT64 Debug
4. Windows MSYS2 UCRT64 Release

CI tetikleyicisi değişikliği, testlerin kapsamını azaltmak için gerekçe değildir.

## 9. Kapsam dışı işler

Bu aşamada aşağıdakiler uygulanmayacaktır:

- Kıta, dağ, ova, deniz, nehir veya kıyı şekli üretimi.
- İklim, yağış, sıcaklık veya biyom hesaplamaları.
- Bitki, hayvan, habitat veya ekoloji üretimi.
- Kaynak dağıtımı, ekonomi, yerleşim veya toplum üretimi.
- NPC, görev veya canlı simülasyon üretimi.
- Chunk streaming, renderer, SDL veya debug görselleştirme.
- Paralel üretim optimizasyonu.
- Save/Load uygulaması veya kayıt formatının değiştirilmesi.
- Mevcut Core, World veya zaman çekirdeğinin gerekçesiz yeniden yazılması.
- Bu aşamanın alt aşamalara bölünmesi veya sonraki yol haritası aşamalarının erkenden başlatılması.

## 10. Kabul ölçütleri

Aşama 4 ancak aşağıdaki koşulların tamamı karşılandığında kapatılabilir:

1. Dünya seed'i ve alt seed/stream türetme sözleşmesi açıkça tanımlanmış ve test edilmiştir.
2. Mevcut PCG32 algoritması ve devamlılık davranışı korunmuş; gerekli yeni RNG kullanım sözleşmeleri bağımsız test edilmiştir.
3. Generation Configuration doğrulanabilir, sürümlü ve World Definition/World Instance ayrımına uygun hâle gelmiştir.
4. Üretim aşamalarının ortak arayüzü, girdi/çıktı, bağımlılık ve hata davranışları belgelenmiş ve uygulanmıştır.
5. Deterministik üretim grafiği bağımlılıkları doğrulamış, döngüleri reddetmiş ve kararlı yürütme sırası üretmiştir.
6. Aynı sürüm ve aynı girdiler aynı gözlemlenebilir üretim sonucunu vermiştir.
7. Farklı seed'lerin farklı sonuç üretme davranışı kontrollü testlerle gösterilmiştir.
8. Üretim aşamaları bağımsız test edilebilir durumdadır.
9. Generation ayrı bir CMake hedefi ve bağımsız Catch2 test hedefi olarak yapılandırılmıştır.
10. Core, World ve zaman çekirdeği regresyon testleri geçmiştir.
11. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI işlerinin tamamı başarılıdır.
12. Mimari belge, test/kabul kanıtları, commit ve CI bağlantıları güncellenmiştir; bilinen sınırlamalar açıkça kaydedilmiştir.

Kabul koşullarından biri eksikse aşama tamamlandı olarak işaretlenmemelidir.

## 11. Uygulama sırası ve çalışma disiplini

Çalışma tek bütünlüklü Aşama 4 kapsamı içinde yürütülür. Uygulama sırasında tasarım, kod, test ve dokümantasyon birbirini doğrulayacak şekilde birlikte ilerletilir; bu başlıklar ayrı aşama veya erken kabul kapıları değildir.

- Hedef dal `feature/procedural-generation-core` olarak kalır.
- `main` dalına doğrudan yazılmaz; yeni dal açılmaz, başka dala geçilmez, merge/rebase/force-push yapılmaz.
- `docs/foundation` plan ve mimari referans dalıdır; uygulama kodu bu dala yazılmaz.
- Aşama 4 sırasında mevcut Core, World ve zaman çekirdeği sözleşmeleri korunur.
- Herhangi bir bağlayıcı mimari değişiklik gerekiyorsa uygulamadan önce gerekçesi ve etkisi ADR ile karara bağlanır.
- Aşama tamamlanma iddiası yalnızca gerçek test ve CI sonuçları görüldükten sonra yazılır.

## 12. Başlangıç değerlendirmesinin özeti

Aşama 4 için C++20/CMake/test altyapısı, Core Foundation, deterministik PCG32 RNG ve coğrafi kimlik/adresleme temeli mevcuttur. Yeni geliştirme ihtiyacı; seed türetme politikası, Generation yapılandırması, üretim aşaması sözleşmesi ve deterministik üretim grafiğidir.

Dolayısıyla mevcut altyapı Aşama 4'e başlamak için yeterlidir. Bu planın amacı mevcut altyapıyı tekrar kurmak değil, onun üzerine sınırları belirli bir Generation katmanı eklemektir.

**Tarihsel not:** Bu plan tek başına uygulama kabulü değildir. Aşama 4 daha sonra tamamlanmış ve kapatılmıştır; güncel uygulama ve CI kanıtları `procedural-generation-core-implementation.md` içinde kayıtlıdır. Plan maddeleri, uygulama raporuyla çeliştiğinde gerçekleşen durum için uygulama raporu ve roadmap esas alınır.
