# Eldoria — Geliştirme Yol Haritası

- Durum: Genel yol haritası; Dünya Zamanı ve Takvim Temeli (Aşama 2B) ile Core Foundation (Aşama 2) ve Bölgesel Dünya Koordinatları ve Adresleme (Aşama 3) tamamlandı.
- Sürüm: 0.2

> **Güncel durum notu (2026-12-03):** Aşama 2B ve Aşama 3 tamamlanmış ve kapatılmıştır. Aşama 2B'nin güncel mimari kaydı, uygulama kapsamı, doğrulama kanıtları ve sınırları için [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md) tek kanonik kaynaktır. Aşama 3'ün adresleme sözleşmesi [Bölgesel Dünya Koordinatları ve Adresleme](../architecture/regional-world-addressing.md), bağlayıcı tasarım kararları ise [ADR-0007](../decisions/ADR-0007-world-grid-addressing.md) içindedir. Aşağıdaki tamamlanmış aşamaların kapsam ve kabul maddeleri tarihsel kayıt niteliğindedir; açık iş listesi değildir.

## Geliştirme ilkeleri

- Dünya, oyuncudan önce geliştirilir.
- Her aşama ölçülebilir bir çıktı üretir.
- Bir aşama, kendi otomatik testleri ve kabul koşulları sağlanmadan tamamlanmış sayılmaz.
- Görsel altyapı simülasyonla paralel ilerler; ilk hedefi teknik gözlem ve doğrulamadır.
- Python tabanlı önceki Eldoria çalışmaları tasarım ve davranış referansıdır; yeni C++ projesine doğrudan kod veya mimari kopyalanmaz.
- Eldoria Engine ayrı bir projedir; bu depo onunla karıştırılmaz.

## Aşama 0 — Mimari ve teknik standartlar

Çıktılar:
- mimari tasarım belgesi,
- teknik standartlar,
- mimari karar kayıtları,
- modül bağımlılık kuralları,
- aşamalı yol haritası.

Kabul:
- temel kararlar kayıt altına alınmış,
- açık kararlar listelenmiş,
- ilk uygulama aşamasının sınırları tanımlanmış olmalıdır.

## Dünya oturumu ve senaryo kapsamı

Aynı dünya altyapısı üç başlangıç biçimini destekleyecektir:

1. Her yeni kayıt için bağımsız prosedürel dünya.
2. Birden fazla bağımsız kaydın kullanabileceği ortak/sabit dünya tanımı.
3. Önceden hazırlanmış dünya ve başlangıç koşullarına sahip özel senaryo.

Bu destek, ilk dünya üretim prototipinde World Definition ile World Instance/Save Game ayrımının doğrulanmasını gerektirir. Çok oyunculu ortak canlı dünya bu kapsamda değildir.

## Aşama 1 — Proje iskeleti ve geliştirme altyapısı (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** Minimal `eldoria_app` hedefi, `.clang-format` ve `.clang-tidy` yapılandırmaları eklendi; README kullanım notları güncellendi. GitHub Actions üzerinde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release yapılandırmalarının configure, build ve CTest adımları başarılıdır. [CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47071052924).

Kapsam:
- CMake tabanlı C++20 proje iskeleti,
- derleyici ve araç zinciri doğrulaması,
- temel uygulama hedefi,
- Catch2 test hedefi,
- clang-format ve clang-tidy yapılandırması,
- ilk CI iş akışı,
- bağımlılık yönetimi ve build klasörü düzeni.

Kabul:
- temiz checkout üzerinden belgelenmiş komutlarla derleme yapılabilmeli,
- test hedefi çalışmalı,
- Debug ve Release yapılandırmaları doğrulanmalı,
- CI aynı temel kontrolleri çalıştırmalıdır.

## Aşama 2 — Core temeli (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** Kod ve mimari belgelendirme tamamlandı. Son kod commit'i `3ce2277` üzerinde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tamamı başarılı oldu. CMake yapılandırma, derleme ve otomatik test adımları dört işte de geçti. [Son CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47077238101).

Kapsam ve uygulama:
- Ortak 64 bit StrongId türü; ActorId, ActionId ve EventId için geriye dönük uyumlu kullanım.
- Genel integral toplama, çıkarma, çarpma ve daraltıcı dönüşüm için taşma kontrollü yardımcılar.
- Floating-point Vector2 temel matematiği; dünya koordinatı, grid, fizik veya çarpışma sistemi kapsam dışıdır.
- PCG32 algoritması Core katmanına taşındı; pcg32-xsh-rr-v1 sürümü, durum devamlılığı ve Simulation uyumluluk adları korundu.
- Mevcut WorldTick ve MonotonicClock soyutlamaları korundu; WorldClock ilerletme yetkisi ve zaman çekirdeği değişmezleri değiştirilmedi.
- Ortak Error, Diagnostic ve Result sözleşmeleri eklendi; mevcut modül sonuçları topluca dönüştürülmedi.
- Core'a bağımlı olmayan bağımsız eldoria_core_tests hedefi eklendi.

Kabul:
- Core, Simulation ve App katmanlarına bağımlı olmamalıdır.
- ActorId, ActionId ve EventId farklı güçlü türler olmalı; mevcut kullanım biçimleri korunmalıdır.
- İşaretli/işaretsiz aritmetik ve dönüşüm sınırları çıktı değerini bozmadan reddedilmelidir.
- Vector2, Result, Diagnostic ve RNG devamlılığı otomatik testlerle doğrulanmalıdır.
- Mevcut zaman çekirdeği ve simülasyon testleri gerileme olmadan geçmelidir.
- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tamamı başarılı olmalıdır.

Ayrıntılı sözleşmeler: [Core Foundation mimari belgesi](../architecture/core-foundation.md).

## Aşama 2B — Dünya zamanı ve takvim temeli (TAMAMLANDI — 2026-12-02)

**Durum: TAMAMLANDI.** Bu aşama Core zaman türlerinden sonra, dünya üretimi ve canlı simülasyon sistemlerinden önce yürütülmüştür. Aşağıdaki kapsam ve kabul maddeleri tamamlanan çalışmanın tarihsel kapsam kaydıdır.

Kapsam:
- `WorldTick` ve `WorldClock`,
- monoton gerçek zaman adaptörü,
- 60 Hz sabit simülasyon adımı ve carry accumulator,
- pause sözleşmesi,
- World Definition'a bağlı `WorldCalendar`,
- deterministik `SimulationScheduler`,
- temel `ActionSystem` zaman sözleşmesi,
- kontrollü `TimeSkipController` prototipi,
- zaman ve aksiyon durumlarının kayıt sözleşmesi.

Kabul:
- 60 gerçek saniye 3.600 tick üretmeli,
- render FPS değişiminde zaman doğruluğu korunmalı,
- biriken süre kaybolmamalı,
- pause ve uygulama kapalıyken dünya zamanı ilerlememeli,
- farklı takvim tanımları aynı WorldTick altyapısını kullanmalı,
- zaman atlaması olayları işlemeli ve kritik olayda kesilebilmeli,
- aksiyonlar dünya saatini değiştirmeden ilerlemeli,
- olay ve aksiyonlar kayıt/yükleme testleriyle doğrulanmalıdır.

Aşama 2B kapatılmıştır. Ekonomi, ekoloji, NPC faaliyetleri ve uzun süreli dünya simülasyonları kendi zaman mekanizmalarını geliştirmemeli; ortak WorldClock ve zaman sözleşmelerini kullanmalıdır.

## Aşama 3 — Bölgesel dünya koordinatları ve adresleme (TAMAMLANDI — 2026-12-03)

**Durum: TAMAMLANDI.** Aşama, tek ve bütünleşik geliştirme çalışması olarak tamamlandı. Önce Core kimlik ve matematik altyapısı denetlendi; çalışan Core API'leri gerekçesiz değiştirilmeden adresleme sistemi bu altyapının üzerine kuruldu. Coğrafi kimlikler, ebeveyn-çocuk sahipliği, sonlu dünya sınırları ve chunk adresleme sözleşmeleri uygulandı. Son kod commit'i `e654c82c5ae975d36848ad17a67fbfc5abc64b62` üzerinde Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release olmak üzere dört zorunlu CI işi başarılıdır. [Aşama 3 son CI doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47084973766).

Kapsam ve uygulama:
- World, Continent, GeographicRegion, LocalArea ve Chunk için ayrı güçlü kimlikler.
- Dünya-yerel işaretli grid koordinatları ve chunk/local adres dönüşümleri.
- Negatif koordinatların matematiksel floor bölmesiyle deterministik adreslenmesi.
- Sekiz yönlü chunk komşuluğu ve taşma güvenliği.
- Sonlu WorldBounds ve dünya sınırında wrap yapmayan komşuluk kontrolü.
- Açık ebeveyn kimliği taşıyan coğrafi kayıt türleri.
- Ebeveyn kimliği ve çocuk sınır kapsaması doğrulaması.
- Aynı ebeveyne bağlı kardeş alanların örtüşmeme kuralı.
- LocalArea ve dünya sınırlarının chunk ölçülerine hizalanması; chunk'ın tek LocalArea'ya ait olması.
- Bağımsız otomatik testler ve dört zorunlu CI yapılandırması.

Kabul:
- Mevcut Core kimlik ve matematik API'leri gerekçesiz değiştirilmedi.
- Coğrafi kimlik türleri birbirine karışmayacak şekilde ayrı StrongId türleri olarak tanımlandı.
- Pozitif/negatif koordinat adres dönüşümleri ve sınır/taşma durumları test edildi.
- Chunk komşuluğu deterministik; taşma ve dünya dışı komşuluk sorguları hata döndürüyor.
- Her çocuk kayıt doğrudan ebeveyn kimliğini taşıyor; çocuk sınırları ebeveyn içinde kalıyor.
- Kardeş alanların örtüşmesi reddediliyor; ortak kenara izin veriliyor.
- ChunkId ve ChunkAddress ayrı kavramlar olarak korunuyor.
- Core ve zaman çekirdeği regresyon testleri dört CI yapılandırmasında geçti.

Tasarım kararı: [ADR-0007 — Dünya Yerel Grid Adresleme](../decisions/ADR-0007-world-grid-addressing.md). Teknik sözleşme: [Bölgesel Dünya Koordinatları ve Adresleme](../architecture/regional-world-addressing.md).

## Aşama 4 — Prosedürel üretim çekirdeği

Kapsam:
- dünya seed'i ve alt seed politikası,
- üretim aşaması arayüzleri,
- deterministik üretim grafiği,
- üretim yapılandırması ve sürümleme.

Kabul:
- aynı sürüm ve aynı girdiler aynı üretim sonucunu vermeli,
- farklı seed'ler kontrollü biçimde farklı sonuçlar üretebilmeli,
- üretim aşamaları bağımsız test edilebilmelidir.

## Aşama 5 — Kıtalar ve büyük ölçekli coğrafya

Kapsam:
- kıta yerleşimi,
- büyük ölçekli arazi biçimleri,
- dağ sıraları ve havzalar,
- deniz ve kara dağılımı,
- nehir havzaları için temel veri.

Kabul:
- birden fazla kıta üretilebilmeli,
- coğrafi veriler tutarlı olmalı,
- sınır ve komşuluk testleri geçmelidir.

## Aşama 6 — İklim ve biyomlar

Kapsam:
- sıcaklık ve yağış girdileri,
- mevsimsel parametreler,
- yükselti ve coğrafyanın iklime etkisi,
- biyom sınıflandırması.

Kabul:
- biyom dağılımı girdilerle tutarlı olmalı,
- iklim ve coğrafya arasındaki kurallar test edilebilmelidir.

## Aşama 7 — Ekoloji ve canlı sistemlerinin temeli

Kapsam:
- bitki toplulukları,
- hayvan popülasyonları,
- habitat ve yaşam koşulları,
- basit ekolojik etkileşimler.

Kabul:
- popülasyonlar zaman adımlarıyla değişebilmeli,
- temel ekolojik sınırlar ve geçişler test edilmelidir.

## Aşama 8 — Kaynaklar ve doğal döngüler

Kapsam:
- doğal kaynak stokları,
- yenilenme ve tüketim,
- kaynakların biyom/coğrafya ilişkisi,
- bölgesel kaynak muhasebesi.

Kabul:
- kaynak miktarları kurallara göre değişmeli,
- tüketim ve yenilenme dengeleri izlenebilmelidir.

## Aşama 9 — Hibrit simülasyon altyapısı

Kapsam:
- simülasyon ayrıntı seviyeleri,
- etkin/uzak bölge yönetimi,
- özet simülasyon ve zaman atlatma,
- bölge yeniden etkinleştirme,
- olay önceliği ve catch-up kuralları.

Kabul:
- bölge ayrıntı seviyesi değiştirirken durum kaybı olmamalı,
- uzak zaman ilerlemesi tanımlı kurallarla hesaplanmalı,
- önemli olaylar uzak bölgelerde de korunmalıdır.

## Aşama 10 — Yerleşimler ve toplumlar

Kapsam:
- yerleşim koşulları,
- nüfus ve ihtiyaçlar,
- üretim ve tüketim,
- topluluk yapıları,
- yerleşimler arası ilişkiler.

Kabul:
- yerleşimler dünya koşullarına bağlı biçimde var olabilmeli,
- nüfus ve kaynak değişimleri izlenebilmelidir.

## Aşama 11 — NPC ve canlı faaliyetleri

Kapsam:
- bireysel varlık modeli,
- ihtiyaç ve faaliyetler,
- hareket ve görev davranışları,
- yerel etkileşimler,
- uzak bölgelerde toplulaştırılmış faaliyetler.

Kabul:
- bireysel ve toplulaştırılmış davranışlar arasında tutarlı geçiş sağlanmalıdır.

## Aşama 12 — Kalıcılık ve dünya devamlılığı

Kapsam:
- dünya kaydetme/yükleme,
- seed ve üretim sürümü,
- değişiklik kayıtları,
- kayıt sürümleme,
- bozuk kayıt yönetimi.

Kabul:
- kaydedilen dünya yeniden yüklendiğinde temel durumu korumalı,
- prosedürel temel ile sonradan değişiklikler doğru birleştirilmelidir.

## Görsel altyapı — Paralel teknik hat

Bu hat Aşama 1'den itibaren kontrollü biçimde ilerler:

1. SDL3 ile pencere ve giriş doğrulaması,
2. basit debug çizim altyapısı,
3. dünya koordinatlarını debug görünümünde gösterme,
4. yükseklik, biyom ve bölge verisini görselleştirme,
5. chunk yükleme ve simülasyon ayrıntı seviyelerini gösterme,
6. performans sayaçları ve debug panelleri.

Bu hat, dünya simülasyonu aşamalarını bloke etmemelidir. Nihai renderer ve grafik API'si teknik prototip ve donanım uyumluluğu değerlendirmesinden sonra seçilir.

## Aşama geçiş kuralı

Her aşama için ayrı bir çalışma kaydı hazırlanır:

- amaç ve kapsam,
- değiştirilecek modüller,
- bağımlılıklar,
- test planı,
- kabul ölçütleri,
- performans beklentisi,
- tamamlanma ve bilinen sınırlamalar.

Bir aşamanın sonraki aşamaya geçişi, kodun derlenmesinin ötesinde test ve kabul kanıtı gerektirir.
