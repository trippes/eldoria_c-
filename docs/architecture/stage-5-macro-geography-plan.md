# GY-05 — Kıtalar ve Büyük Ölçekli Coğrafya: Mimari Plan

- Durum: TAMAMLANDI ve KAPATILDI — plan uygulandı, kabul kanıtları ve kapanış raporu yayımlandı
- Tarih: 2026-12-03
- Yol haritası: [development-roadmap.md](../roadmap/development-roadmap.md)
- Önkoşullar: GY-03 — Bölgesel Dünya Koordinatları ve Adresleme; GY-04 — Prosedürel Üretim Çekirdeği
- Planın amacı: GY-05 uygulamasına başlamadan önce kapsamı, veri sözleşmelerini, üretim sırasını, doğrulama ve kabul ölçütlerini bağlayıcı biçimde netleştirmek.

## 1. Amaç

GY-04'teki genel ve deterministik Generation Core'u kullanarak World Definition girdilerinden **makro coğrafya** üretmek: kara/deniz dağılımı, kıta ve büyük kara kütlesi bileşenleri, büyük ölçekli yükselti şekilleri, dağ kuşakları ve temel drenaj/havza ağı.

Bu aşama, Eldoria'nın fiziksel dünyasını daha sonraki iklim, biyom, ekoloji ve yerleşim sistemlerinin kullanacağı tutarlı bir coğrafi temel haline getirir. Amaç gerçekçi görünen tek bir harita algoritması değil; sürümlenebilir, test edilebilir, seed ile tekrar üretilebilir ve ileride bölgesel ayrıntıya genişletilebilir bir üretim sözleşmesidir.

## 2. Kapsam

### Dahil

- Dünya konfigürasyonuna bağlı makro ölçekli kara/deniz alanı üretimi.
- Birden fazla, birbirinden ayrılmış kara kütlesi/kıta bileşeninin tanımlanması.
- Büyük ölçekli yükselti alanları ve dağ kuşağı/omurga adaylarının oluşturulması.
- Yükselti ve kara/deniz maskesinden türetilen akış yönü, drenaj bağlantısı ve havza/nehir başlangıç ağı.
- Coğrafi çıktıların WorldId ve mevcut grid/chunk adresleme sözleşmesiyle ilişkilendirilmesi.
- Generation Core stage graph üzerinden bağımlılıkların, artifact'lerin ve hata/diagnostic akışının tanımlanması.
- Deterministik testler, kalite invariantları, CI ve performans ölçümleri.

### Hariç

- İklim, sıcaklık, yağış, rüzgâr ve mevsim simülasyonu.
- Biyom, bitki, hayvan, ekoloji ve doğal kaynak dağıtımı.
- İnsan/ırk yerleşimleri, şehirler, ekonomi, tarih veya NPC üretimi.
- Hücre/Chunk içi oyun oynanabilir arazi, collision, navigasyon, fizik ve renderer.
- Küresel fiziksel projeksiyon, gezegen eğriliği, tektonik simülasyon veya jeolojik zaman simülasyonu.
- Streaming/cache, disk persistence, paralel graph execution ve LOD runtime altyapısı.
- GY-04 Generation Core'un yeniden tasarlanması ya da Core/World adresleme API'lerinin sebepsiz değiştirilmesi.

## 3. Mimari ilkeler ve mevcut sözleşmeler

1. **World Definition / Generation Configuration / World Instance** ayrımı korunur. Üretim girdileri ve generator/schema sürümleri açıkça kaydedilebilir olmalıdır.
2. GY-04'ün seed/stream politikası `eldoria-fnv1a64-splitmix64-v1` ve mevcut RNG algoritma/sürüm sözleşmeleri yeniden tanımlanmaz. Coğrafi alt alanlar kendi deterministik stream/domain kimliklerini kullanır; bir aşamanın RNG tüketimi diğer aşamaların çıktısını değiştirmemelidir.
3. GY-04 graph'ının bağımlılık doğrulaması ve deterministik topolojik sıralaması kullanılır. Çalışma sırası, container iterasyonu veya thread scheduling sonuç üzerinde etkili olamaz.
4. GY-03'ün WorldBounds, signed grid, half-open bounds, WorldId ve chunk dimensions kuralları aynen geçerlidir. WorldBounds adresleme sınırıdır; fiziksel küre/projeksiyon olduğu varsayılmaz.
5. Üretim modeli fiziksel gerçekçiliğe dair iddialarını sınırlı tutar: GY-05 “tektonik olarak bilimsel simülasyon” değildir; kontrollü procedural macro-geography üreticisidir.
6. Kütüphane Core/World/G­eneration katmanlarının mevcut bağımlılık yönünü bozmaz; App veya renderer bağımlılığı eklemez.
7. Herhangi bir çözünürlük, ölçü birimi veya dünya topolojisi mevcut belgelerde kararlaştırılmamışsa kodda gizli sabit olarak belirlenmez; World Generation Configuration içinde açık, doğrulanmış parametre veya ADR konusu yapılır.

## 4. Girdi ve çıktı sözleşmesi

### Girdiler

- Geçerli World Definition: WorldId, sonlu WorldBounds ve kararlı ChunkDimensions.
- Sürümlü Generation Configuration: seed, generator/schema version ve makro coğrafya parametreleri.
- GY-04 GenerationContext ve typed artifact/dependency/error sözleşmeleri.
- Gerekirse kullanıcı tarafından seçilen dünya profili (ör. kıta sayısı aralığı, kara oranı aralığı); bu profil yalnızca açık config alanları olarak tanımlanır, varsayılanlar dokümante edilir.

Eksik, çelişkili, sınır dışı veya sürümü desteklenmeyen girdiler sessizce normalize edilmez; doğrulama hatası/Diagnostic döndürülür.

### Çıktı

WorldId ile nitelendirilmiş, sürümlü ve bağımsız doğrulanabilir **MacroGeography artifact seti**. Asgari mantıksal içerik:

- world extent ve kullanılan coğrafi çözünürlük/ölçek metadatası,
- kara/deniz sınıflandırma maskesi,
- makro yükselti alanı (deniz seviyesi referansına göre işaretli veya açık sınıflandırmalı),
- kıta/kara-kütlesi bileşen kimlikleri ve sınır/özetleri,
- dağ kuşağı/relief sınıfları veya alanları,
- drenaj yönü/bağlantı grafiği ve havza kimlikleri,
- kullanılan seed-domain, generator ve artifact schema sürümleri,
- kalite doğrulama raporu/diagnostic'leri.

Bu liste kavramsal sözleşmedir; GY-05 implementasyon planında mevcut repo tipleri incelenerek tek bir kanonik artifact modeline indirgenmelidir. Aynı veriyi farklı modüllerde kopyalayan paralel gerçek kaynaklar oluşturulmamalıdır.

## 5. Önerilen üretim DAG'ı

Aşağıdaki sıra veri bağımlılığını ifade eder; her node GY-04 GenerationStage olarak kayıt edilir ve typed artifact üretir.

1. **InputValidation** — World Definition ve GY-05 config doğrulaması.
2. **MacroDomainPartition** — dünya extent'i için açık makro örnekleme/çözünürlük alanı ve domain metadata'sı.
3. **LandSeaField** — deterministik kara/deniz alanı; sınır politikası ve hedef oran/parametre aralıkları config'ten gelir.
4. **LandmassClassification** — kara maskesindeki bağlı bileşenleri sınıflandırır; kıta/kara-kütlesi etiketleme ve minimum boyut kuralları.
5. **MacroReliefField** — kara/deniz maskesiyle uyumlu, ölçekli yükselti alanı.
6. **MountainBelts** — relief alanından ve bağımsız domain stream'lerinden dağ kuşağı/omurga adaylarını üretir; maskeler ve yükseltiyle çelişmemelidir.
7. **DrainageAndBasins** — yükselti alanından deterministik akış yönü, outlet/terminal koşulları ve havza bağlantılarını üretir; cycle ve içe akış/terminal durumları doğrulanır.
8. **GeographyValidation** — tüm artifact'ler için global invariant/kalite kontrolü.
9. **MacroGeographyAssembly** — doğrulanmış artifact'leri tek sürümlü sonuç zarfında toplar.

Graph bağımlılıkları açık olmalı; örneğin LandmassClassification LandSeaField'e, MacroReliefField kara maskesine, DrainageAndBasins MacroReliefField'e bağımlıdır. Stage'ler gizli global state veya birbirlerinin RNG durumunu tüketerek haberleşmez.

## 6. Veri modelleme kararları

- **Adresleme vs. fiziksel alan:** GY-03 grid adresiyle coğrafi örnekleme modeli ayrı tutulur. Grid hücresinin fiziksel kilometre/metre karşılığı config veya World Definition içinde açıkça belirlenmeden varsayılmaz.
- **Çözünürlük:** Makro üretimin örnekleme çözünürlüğü chunk dimensions ile otomatik eşit kabul edilmez. Çok büyük dünya hedefinde chunk başına tek değer üretmek kıta şekillerini bozabilir; çözünürlük, örnekleme ve chunk'a aktarım politikası tasarımda açıkça kararlaştırılmalıdır.
- **Sınırlar:** WorldBounds dışındaki örnekler için wrap-around varsayılmaz. Kenar koşulu açık config/ADR kararıdır; komşu uçları birleştiren toroidal dünya mevcut GY-03 davranışına örtük olarak eklenemez.
- **Kimlikler:** Kıta/kara kütlesi kimliği konumdan ayrı kimliktir. Kimlik atama deterministik ve üretim sürümü içinde kararlı olmalıdır; bileşen tarama sırasına veya unordered container iterasyonuna bağlanamaz.
- **Artifact sahipliği:** Üretim sırasında ara alanların sahibi Generation artifact/context sözleşmesidir. World Foundation kayıtlarıyla aynı veriyi iki ayrı authoritative store'a dönüştürmeden, kabul edilen nihai çıktının saklama/erişim sorumluluğu netleştirilir.
- **Nehirler:** Bu aşamadaki drenaj ağı temel topografik akış/havza altyapısıdır. Akış debisi, yağış, mevsim, erozyon, delta ve gerçek hidrodinamik simülasyon kapsam dışıdır.

## 7. Determinizm ve tekrar üretilebilirlik

Aynı World Definition, Generation Configuration, generator/schema sürümleri ve seed ile:

- aynı artifact içerikleri ve kararlı kimlikler,
- aynı graph doğrulama/diagnostic sonuçları,
- aynı kalite raporu,
- aynı hash/özet değerleri

elde edilmelidir.

Her coğrafi üretim domain'i için sabit ve sürümlü stream/domain key kullanılır. Bir generator'a yeni rastgele çekim eklenmesi diğer bağımsız domain'lerin sonuçlarını değiştirmemelidir. Farklı seed'in farklı sonuç üretmesi tek başına kalite kanıtı değildir; invariant ve dağılım testleri ayrıca gerekir.

## 8. Test ve kalite doğrulama stratejisi

### Birim testleri

- config aralıkları, WorldBounds ve ölçek parametreleri doğrulaması,
- maskelerin ve alanların extent/WorldId uyumu,
- kara bileşenleri için deterministik etiketleme,
- kıta/landmass kimliklerinin tekrar üretilebilirliği,
- yükselti alanı değer sınırları ve kara/deniz tutarlılığı,
- dağ kuşağının kara maskesi/relief kurallarına uyumu,
- drenaj grafiğinde cycle, invalid edge, bounds dışı node ve terminal/outlet invariants,
- Stage failure/diagnostic propagation.

### Property/invariant testleri

- tüm çıktı örnekleri world extent ve seçilen çözünürlükle tutarlı,
- hiçbir artifact başka WorldId'ye ait adres taşımaz,
- tüm bileşen etiketleri deterministic ve geçerli,
- config ile imkânsız istenen koşullar açık hata üretir (sessiz sonsuz döngü/sonsuz retry yok),
- aynı girdide bit-for-bit veya canonical serialization/hash eşitliği,
- RNG domain izolasyonu ve aşama yürütme sırası bağımsızlığı.

### Integration/regression

- GY-04 Generation graph ile uçtan uca macro-geography pipeline,
- Core, World addressing ve GY-04 testlerinin regresyonu,
- Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI,
- deterministik seed corpus: küçük, orta, sınır durumlu ve yüksek kara/az kara profilleri,
- CI'da süre ve bellek regresyonu için ölçülebilir baseline (başlangıçta raporla; eşik, ölçümden sonra kararlaştır).

### Görsel/istatistiksel kalite

Testler yalnızca tek “güzel” seed'e bağlanmamalıdır. Seed corpus üzerinde kara oranı, bileşen sayısı/boyutları, yükselti dağılımı, dağ kuşağı yoğunluğu ve drainage terminal davranışı gibi ölçülebilir metrikler raporlanır. İlk sürümde bu metriklerin kabul aralıkları kalibre edilmiş config/profil değerlerinden türetilir; rastgele keyfi sabitler olarak kodlanmaz. Debug visualization bu aşamanın zorunlu runtime renderer'ı değildir; test artifact'lerini dışa aktarabilen basit bir inceleme yolu yeterlidir.

## 9. Performans ve ölçek

- Algoritmalar tüm dünya hücrelerini birden fazla kez kopyalayan gereksiz ara buffer'lardan kaçınmalıdır.
- Makro üretim bellek maliyeti ve çalışma süresi; world extent, sample resolution ve stage başına ölçülmelidir.
- En az küçük/orta/büyük konfigürasyon benchmark girdileri tanımlanır; gerçek hedef donanımın 4 GB RAM gibi düşük kaynak profilleri göz önünde bulundurularak bellek tepe noktası raporlanır.
- GY-05'te streaming veya parallel execution implementasyonu zorunlu değildir. Ancak veri modeli ve generator'lar gelecekte bölgesel/tiled üretime ayrılabilir olmalı; global mutable RNG ve tek devasa mutable state bu yolu kapatmamalıdır.
- Büyük dünya için çözünürlük azaltma veya downsampling varsa deterministik, sürümlü ve açık bir politika olmalıdır; sessiz lossy conversion kabul edilmez.

## 10. Uygulama iş akışı ve dosya sınırları

Aşama, kullanıcı onayıyla tek bütünleşik geliştirme çalışması olarak uygulanır; burada yazılanlar önceden kod değişikliği izni değildir.

Önerilen uygulama inceleme sırası:
1. GY-04 API/implementation ve mevcut artifact/type kullanımını branch üzerinde yeniden doğrula.
2. Core/World adresleme tipleriyle Generation API'nin gerçek birleşim noktalarını belirle.
3. Çözünürlük, world edge policy, landmass minimum/maximum semantics ve canonical artifact formatı için açık kararları ADR/config sözleşmesine bağla.
4. Generator stage'lerini, artifact tiplerini ve testleri aynı bütünleşik değişiklikte ekle.
5. CMake target bağımlılıklarını mevcut yönü koruyarak güncelle; renderer/App bağımlılığı ekleme.
6. Dört CI yapılandırmasını çalıştır; benchmark/seed corpus ve kabul kanıtlarını belgeye kaydet.
7. Uygulama kapanış kaydı, roadmap durumu ve bilinen sınırlamaları kanıtlarla güncelle.

Yeni dosya önerileri (mevcut repo düzeni ve adlandırması doğrulandıktan sonra):
- `docs/architecture/stage-5-macro-geography-plan.md` (bu plan; canonical path)
- `docs/architecture/macro-geography-generation.md` (uygulama tamamlanınca kanonik teknik sözleşme)
- `docs/decisions/ADR-00xx-macro-geography-resolution-and-edge-policy.md` (açık kararlar kapatılırsa)

Kod modüllerinin isimleri mevcut CMake/source layout görülmeden kesinleştirilmemelidir.

## 11. Kabul kriterleri — GY-05 kapanış kapısı

GY-05 ancak aşağıdakilerin tümü kanıtlandığında tamamlanır:

1. World Definition ve sürümlü config ile birden fazla makro kara-kütlesi/kıta üretilebiliyor.
2. Kara/deniz maskesi, yükselti ve temel drenaj/havza çıktıları aynı world extent ve birbirleriyle tutarlı.
3. Kıta/landmass etiketleri ve tüm üretim artifact'leri aynı seed/config/version için deterministik.
4. Coğrafi domain stream'leri birbirinden izole; bir stage'in RNG tüketimi unrelated outputs'u değiştirmiyor.
5. Generation graph dependency/cycle/invalid-input hatalarını açık Diagnostic ile bildiriyor.
6. Dünya sınırı, çözünürlük, kimlik ve drainage invariants otomatik testlerle kapsanıyor.
7. Seed corpus'ta dağılım/kalite metrikleri raporlanıyor; tek seed görsel demosu kabul yerine geçmiyor.
8. Küçük/orta/büyük world benchmark'larında süre ve peak memory ölçülüp kaydediliyor.
9. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI başarılı; GY-03/4 ve Core regresyonları geçiyor.
10. Uygulama kaydı, commit ve CI run kanıtları roadmap'e işleniyor; kalan sınırlamalar ve sonraki aşama bağımlılıkları açıkça yazılıyor.

## 12. Sonraki aşamalara arayüz

- GY-06 (İklim/Biyom): macro relief, elevation, coast/land-sea classification ve drainage/basin artifact'lerini tüketir; GY-05 generator'larını yeniden çalıştırıp farklılaştırmamalıdır.
- GY-07–GY-08: habitat ve doğal kaynak dağılımı, GY-05 coğrafyasına ve GY-06 iklim/biyom sonuçlarına bağlanır.
- GY-09: uzak bölge simülasyonunu coğrafi artifact'lerden ayırır; GY-05'in kendisi runtime simulation LOD çözmez.

## 13. Uygulama öncesi açık kararlar — tarihsel kayıt (tamamı kapatıldı)

Aşağıdaki maddeler, GY-05 uygulaması başlamadan önce açık bırakılmış karar alanlarının tarihsel listesidir. Bunlar artık açık iş veya bekleyen karar değildir; uygulama sırasında ADR-0008 ve sürümlü yapılandırma sözleşmesiyle kapatılmıştır:
- Makro sample resolution'ın World Definition, Generation Configuration veya profil tarafından nasıl tanımlanacağı.
- Grid'in fiziksel ölçü birimine bağlanıp bağlanmayacağı ve bunun dünya başına sabitliği.
- LandSeaField üretim yöntemi ve kullanıcıya sunulacak parametre yüzeyi.
- Minimum kıta boyutu, kıta sayısı hedefi ve küçük ada/fragment politikası.
- WorldBounds kenarlarında üretim sınır koşulu; wrap-around olmaması mevcut default sözleşmedir.
- Canonical artifact serialization/hash biçimi ve büyük alanların saklanma biçimi.
- Drenajda sink/closed basin kabulü ve terminal outlet kuralları.
- Hedef bellek/çalışma zamanı bütçeleri için ölçüm cihazı ve CI eşiği.

Kararlar uygulama sırasında ADR-0008 ve sürümlü yapılandırma sözleşmesiyle kayıt altına alındı; örtük ve gelişigüzel sabitlerden kaçınıldı.


## 14. Mimari denetim bulguları ve uygulama öncesi karar önerileri — tarihsel kayıt

Bu bölüm, GY-05 planının uygulama öncesi mimari denetiminde belirlenen belirsizlikleri ve o tarihte önerilen karar yolunu tarihsel olarak kaydeder. Buradaki öneriler güncel talimat veya açık iş değildir: ilgili kararlar ADR-0008 ile kabul edilmiş, uygulama sözleşmesine aktarılmış ve GY-05 tamamlanmıştır. Aşağıdaki alt bölümler geçmiş planlama bağlamını korumak içindir.

### 14.1 Makro çözünürlük ve fiziksel ölçek

**Bulgu:** Makro örnekleme çözünürlüğünün chunk dimensions ile aynı olmak zorunda olmadığı doğru biçimde belirtilmiştir; ancak örnekleme ızgarasının WorldBounds ile nasıl eşleneceği, çözünürlüğün hangi katmanda sahiplenileceği ve örneklerin chunk/world adreslerine nasıl aktarılacağı henüz kesin değildir.

**Tarihsel öneri (uygulama öncesi):**
- Makro örnekleme çözünürlüğü, World Definition'ın adresleme sınırlarını değiştirmeyen, sürümlü Generation Configuration alanı olarak tanımlansın.
- WorldBounds ile makro örnekleme alanı arasında açık ve deterministik bir dönüşüm sözleşmesi kurulsun. Örnekleme boyutları, hücre merkezi/kenarı kuralı, kapsama ve yuvarlama davranışı belgelenip test edilsin.
- Grid birimlerinin metre/kilometre karşılığı bu aşamada zorunlu tutulmasın. Fiziksel ölçek gerektiren sonraki sistemler için açık bir world-scale parametresi gerekirse ayrı karar alınsın.
- Makro örnekleme çözünürlüğü ile chunk boyutu birbirinden bağımsız kalsın; chunk aktarımı yalnızca tanımlı örnekleme/indeksleme politikasıyla yapılsın.
- Aşırı büyük boyutlar, integer taşması ve bellek tahsisi sınırları config doğrulamasında reddedilsin.

**Kapanışta doğrulanan konu:** ADR veya mimari karar kaydı; örnekleme eşleme şeması; sınır/yuvarlama testleri; küçük, orta ve büyük dünya için bellek hesabı.

### 14.2 Kıta hedefleri, bağlı bileşenler ve küçük kara parçaları

**Bulgu:** Bağlı bileşen sınıflandırması tek başına istenen kıta sayısını veya kıta boyutu dağılımını garanti etmez. LandSeaField'in rastlantısal çıktısı çok sayıda küçük ada, dar boğaz veya istenmeyen parçalı kara üretebilir.

**Tarihsel öneri (uygulama öncesi):**
- Önce kara/deniz alanı üretiminin hedef kara oranı ve dünya profiliyle ilişkisi tanımlansın; kıta sayısı garantisi ile yalnızca hedef/aralık yaklaşımı birbirinden açıkça ayrılsın.
- Bağlı bileşen tanımı için komşuluk kuralı (4-komşu/8-komşu veya seçilen grid topolojisinin eşdeğeri) sabitlensin ve sürümlensin.
- Minimum kara kütlesi eşiği, küçük ada/fragment sınıfları ve kıta adaylarının seçimi açık config semantiğine bağlansın.
- Bileşenleri birleştirme, silme veya yeniden sınıflandırma gerekiyorsa bu işlem ayrı, deterministik ve ölçülebilir bir aşama olsun; sessiz ve keyfî düzeltme yapılmasın.
- Kıta kimlikleri bileşen alanı ve kararlı geometrik sıralama gibi açık bir kanonik kuralla verilsin; hash-map/unordered-container dolaşım sırası kullanılmasın.
- İmkânsız profiller (ör. dünya alanına sığmayan minimum kıta alanları) açık validation Diagnostic üretmeli.

**Kapanışta doğrulanan konu:** Kıta/ada semantiğini tanımlayan karar kaydı; komşuluk ve etiketleme testleri; farklı seed'lerden oluşan corpus üzerinde kıta sayısı, alan dağılımı ve fragment metrikleri.

### 14.3 Drenaj, akış yönü ve havza kuralları

**Bulgu:** Cycle kontrolü gerekli olmakla birlikte tek başına yeterli değildir. Düz yükselti alanları, eşit yükseklikli komşular, kapalı havzalar ve world boundary outlet davranışı deterministik bir akış modeli olmadan belirsiz kalır.

**Tarihsel öneri (uygulama öncesi):**
- Drenaj algoritması seçilmeden önce GY-05'in üreteceği veri sözleşmesi tanımlansın: her kara örneği için akış yönü mü, downstream bağlantısı mı, yoksa yalnızca havza üyeliği mi tutulacağı açık olsun.
- Flat terrain ve eşit yükselti durumlarında cycle üretmeyen deterministik tie-break/flat-resolution kuralı belirlensin.
- Kapalı havzalar geçerli terminal durum olarak desteklenecek mi, yoksa her havza bir outlet'e bağlanacak mı karara bağlansın. İki davranış aynı sürümde örtük biçimde karıştırılmasın.
- WorldBounds kenarındaki akışın outlet sayılıp sayılmayacağı ve deniz hücresine ulaşmanın terminal koşulu olup olmadığı tanımlansın.
- Akış grafiğinin acyclic olması, geçerli downstream hedefleri, terminal node semantiği ve her havzanın tutarlı outlet/closed-basin durumuna sahip olması otomatik invariant olsun.
- Bu aşamada debi, yağış, erozyon veya fiziksel hidrodinamik hesaplanmasın.

**Kapanışta doğrulanan konu:** Drenaj semantiği ve algoritma kararı; düz alan, çukur, eşit yükseklik, sınır ve kapalı havza testleri; cycle-free graph doğrulaması.

### 14.4 Canonical artifact ve platformlar arası deterministik hash

**Bulgu:** Aynı girdide aynı artifact/hash beklentisi belirtilmiştir; fakat canonical serialization henüz tanımlı değildir. Bellek içi nesne temsili veya ham struct byte'ları taşınabilir hash sözleşmesi olamaz.

**Tarihsel öneri (uygulama öncesi):**
- Hash, bellek içi struct belleği üzerinden değil, açıkça tanımlanmış canonical artifact temsili üzerinden hesaplansın.
- Alan sırası, integer genişliği ve işaretliliği, byte order, enum kodlaması, optional alanların temsili ve sürüm başlığı belgelenip sabitlensin.
- Hash girdisi WorldId, generator/schema sürümleri, config ve seed'i kapsayacaksa bunun kapsamı açıkça belirtilecek; içerik hash'i ile üretim kimliği/metadata hash'i gerekirse ayrılacak.
- Kayan nokta değerleri mümkün olduğunca canonical integer/fixed-point temsille veya açık IEEE-754 normalizasyon kurallarıyla ele alınsın; NaN, -0 ve farklı gösterimler için davranış belirlensin.
- Hash algoritması ve canonical format sürümlensin. Hash değişimi format/algoritma değişikliğiyle açıklanabilir olmalı.
- Serialization/persistence bu aşamanın kapsamına alınmıyorsa bile testlerde kullanılacak canonical byte encoding veya canonical field traversal tanımlansın.

**Kapanışta doğrulanan konu:** Canonical format/Hash ADR'si; aynı fixture için Ubuntu ve Windows'ta eşit hash testleri; alan sırası ve sürüm değişikliği regresyon testleri.

### 14.5 Performans ve bellek kabul bütçeleri

**Bulgu:** Benchmark zorunluluğu vardır; ancak hedef dünya boyutları, tepe bellek bütçesi ve CI eşikleri henüz belirlenmemiştir. Ölçüm yapılmadan keyfî eşik koymak da, yalnızca ölçüm raporlayıp regresyonu engellememek de yeterli değildir.

**Tarihsel öneri (uygulama öncesi):**
- Önce küçük/orta/büyük benchmark profillerinin örnekleme boyutları ve beklenen kullanım senaryoları tanımlansın.
- Her aşama için çalışma süresi, peak resident memory veya platformlar arası karşılaştırılabilir bellek metriği, artifact boyutu ve örnek başına maliyet kaydedilsin.
- İlk uygulama baseline'ı ölçüldükten sonra hedef donanım ve CI runner özelliklerine göre toleranslı regresyon eşikleri belirlensin.
- CI'da donanım gürültüsüne duyarlı kesin süre eşikleri yerine, mümkün olduğunda geniş toleranslı regresyon kontrolü veya ayrı benchmark raporu kullanılsın.
- 4 GB RAM hedef profili için toplam bellek bütçesi ve geçici buffer tepe noktası açıkça raporlansın; yalnızca son artifact boyutu yeterli ölçüt sayılmasın.
- Streaming/parallel execution bu aşamada zorunlu değildir; ancak benchmark sonuçları ileride tiled üretime geçiş ihtiyacını gösterecek şekilde kaydedilsin.

**Kapanışta doğrulanan konu:** Tekrarlanabilir benchmark profilleri, baseline raporu, bellek tepe noktası ve gerekçelendirilmiş regresyon eşikleri.

### 14.6 Uygulama öncesi karar kapısı — tarihsel kayıt (kapatıldı)

GY-05 uygulamasından önce aşağıdaki karar alanları ADR-0008 ve uygulama sözleşmesiyle kapatıldı. Liste yalnızca planlama aşamasındaki karar kapısının tarihsel kaydıdır; bekleyen karar içermez:

1. Makro çözünürlük sahibi, WorldBounds eşleme ve örnekleme indeksleme kuralı.
2. Kara/deniz üretim parametreleri, bağlı bileşen komşuluğu, kıta/ada sınıflandırma semantiği.
3. Drenaj veri modeli, flat-terrain çözümü, outlet ve closed-basin politikası.
4. Canonical artifact/hash kapsamı ve platformlar arası eşitlik kuralı.
5. Benchmark profilleri ve ilk bellek/performans ölçüm yöntemi.

GY-03/4 sözleşmelerine ilişkin koruma ilkesi uygulamada da sürdürüldü; mevcut adresleme ve Generation Core yeniden tasarlanmadı.

**Tarihsel planlama denetimi sonucu:** Mimari plan uygulamaya geçiş için uygun bulundu. Bu değerlendirme GY-05 tamamlanmadan önce yapılmıştır; güncel durum GY-05'in tamamlandığı ve kabul edildiğidir.

## 15. Uygulama sonrası durum ve devir

**GY-05 tamamlandı ve kabul edildi (2026-12-03).** Plan, `feature/procedural-generation-core` dalında uygulandı. Dokuz aşamalı DAG mevcut GY-04 GenerationGraph ile bütünleşti; dört CI yapılandırmasının her birinde 226/226 CTest geçti. Üç benchmark profili canonical content/metadata hash fikstürleriyle çapraz-platform doğrulandı ve 256 MiB tepe bellek sınırı sağlandı.

- [GY-05 uygulama kabul kaydı](https://github.com/trippes/eldoria_c-/blob/feature/procedural-generation-core/docs/architecture/stage-5-macro-geography-acceptance.md)
- [Makro coğrafya teknik sözleşmesi](https://github.com/trippes/eldoria_c-/blob/feature/procedural-generation-core/docs/architecture/macro-geography-generation.md)
- [ADR-0008 — Makro coğrafya sözleşmeleri](https://github.com/trippes/eldoria_c-/blob/feature/procedural-generation-core/docs/decisions/ADR-0008-macro-geography-contracts.md)
- [Kapanış raporu](stage-5-macro-geography-closure-report.md)
- [CI kanıtı](https://github.com/trippes/eldoria_c-/actions/runs/47139170997)

Sonraki aşama GY-06 — İklim ve Biyomlar'dır. GY-06, bu aşamanın ürettiği kara/deniz sınıflandırması, yükselti, dağ kuşakları ve drenaj/havza verilerini tüketmeli; GY-05 üretimini yeniden hesaplayıp değiştirmemelidir.
