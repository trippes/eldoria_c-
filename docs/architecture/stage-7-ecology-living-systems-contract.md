# GY-07 — Ekoloji ve Canlı Sistemleri: Detaylı Teknik Sözleşme

- Aşama: GY-07
- Durum: Mimari sözleşme onaylandı; uygulama başlamadı
- Mimari belge dalı: \`docs/foundation\`
- Ön koşullar: GY-04 Prosedürel Üretim Çekirdeği, GY-05 Makro Coğrafya ve GY-06 İklim/Biyomlar tamamlanmış ve kabul edilmiş olmalıdır.
- Dil ve araç zinciri: C++20, mevcut CMake, Catch2/CTest ve mevcut CI matrisi
- Bağlayıcı girdiler: \`MacroGeography\`, \`ClimateBiomes\`, mevcut GenerationGraph/GenerationContext, WorldClock ve WorldCalendar
- Bu belge GY-07'nin kanonik teknik sözleşmesidir. Yol haritası aşama kapsamını, bu belge teknik davranış ve kabul koşullarını tanımlar.

## 1. Amaç ve tasarım ilkesi

GY-07, GY-05'in makro coğrafya örnekleri ve GY-06'nın \`ClimateBiomes\` artifact'i üzerinde çalışan deterministik bir ekolojik temel oluşturur. Sistem; bitki topluluklarının, hayvan popülasyonlarının, habitat uygunluğunun ve temel ekolojik etkileşimlerin dünya zamanı boyunca değişmesini sağlar.

Öncelik, her canlıyı bireysel olarak simüle etmek değil; büyük bir dünyada ekolojik açıdan anlamlı sonuçları düşük bellek ve işlem maliyetiyle korumaktır. Bu nedenle GY-07'nin kanonik durumu makro çözünürlüklü topluluk ve popülasyon kayıtlarıdır.

GY-07 yeni bir coğrafya, iklim, takvim, dünya saati, genel amaçlı simülasyon zamanlayıcısı veya hibrit ayrıntı seviyesi yöneticisi oluşturmaz. Mevcut altyapıyı tüketir ve sonraki aşamalara açık, sürümlü bir ekoloji durumu sunar.

## 2. Onaylanmış mimari kararlar

Aşağıdaki kararlar kullanıcı tarafından onaylanmıştır ve GY-07 uygulamasında değiştirilemez:

| Karar alanı | Onaylanan seçim | Bağlayıcı anlamı |
|---|---|---|
| Bitki temsili | \`community\` | Bitkiler bireysel actor'ler olarak değil, makro örnek başına tür/topluluk kayıtları olarak tutulur. |
| Hayvan temsili | \`population\` | Hayvanlar ilk sürümde bireysel actor'ler değil, tür ve habitat bazlı popülasyon kayıtlarıdır. |
| Ekolojik çözünürlük | \`macro\` | Ekolojik durum GY-05 makro örnek kafesiyle birebir eşleşir. |
| Tür kataloğu | \`procedural\` | Bitki ve hayvan tür kataloğu dünya üretimi sırasında deterministik ve sürümlü biçimde üretilir. |
| Popülasyon hareketi | \`adjacent\` | Popülasyonlar yalnızca GY-05 komşuluk sözleşmesindeki komşu ve uygun makro habitatlara yayılabilir. |
| Güncelleme modeli | \`hybrid\` | Temel ekolojik değişimler günlük zaman adımlarında; mevsime bağlı habitat/uygunluk yeniden değerlendirmeleri mevsim geçişlerinde yapılır. |

Bu tercihler birbirinden bağımsız değildir. Örneğin \`population\` seçimi bireysel hayvan AI'sını, \`macro\` seçimi mikrohabitat simülasyonunu ve \`adjacent\` seçimi uzak mesafeli göç algoritmalarını ilk sürüm kapsamı dışında bırakır.

## 3. Mimari sınırlar ve bağımlılık yönü

### 3.1 Mevcut altyapının kullanımı

- GY-05 \`MacroGeography\` artifact'i makro örnek kimliği/adreslemesi, örnek sayısı, row-major sırası, kara/deniz bilgisi, yükselti, dağ ve drenaj/havza girdileri için kullanılır.
- GY-06 \`ClimateBiomes\` artifact'i mevsimsel sıcaklık, yağış, kuraklık/nemlilik indeksleri ve temel biyom sınıfı için kullanılır.
- GY-04 GenerationGraph, GenerationContext, typed artifact, sürümlü konfigürasyon ve RNG domain türetme altyapısı yeniden kullanılır.
- GY-03/ADR-0008 komşuluk ve sonlu dünya sınırı kuralları korunur. Dünya kenarından karşı kenara wraparound yapılmaz.
- Simülasyon, tek WorldClock ve mevcut SimulationRuntime yürütme/commit sözleşmesini tüketir.
- Mevsim geçişleri WorldCalendar üzerinden yorumlanır. GY-07 kendi takvimini veya mevsim saatini üretmez.

### 3.2 Katman bağımlılıkları

İzin verilen kavramsal yön:

- \`eldoria::generation\`: tür kataloğu ve başlangıç ekoloji durumunu üretir; mevcut World/MacroGeography/ClimateBiomes ve Generation altyapısını tüketir.
- \`eldoria::ecology\`: tür tanımları, topluluk/popülasyon kayıtları, habitat uygunluğu, ekolojik kurallar ve durum tiplerini sağlar.
- \`eldoria::simulation\`: WorldClock/WorldCalendar girdileriyle EcologyState'i ilerleten günlük ve mevsimsel sistemleri barındırır.
- \`eldoria::world\`: mevcut dünya kimlikleri, sınırlar ve makro adresleme sözleşmelerinin sahibidir.

Yasak bağımlılıklar:
- Generation, Simulation, WorldClock, WorldCalendar, App, SDL veya renderer'a bağımlı olamaz.
- Ecology veri modeli App, SDL, renderer, UI veya bireysel actor sunum katmanlarına bağımlı olamaz.
- Ekoloji kendi global saatini, tick sayacını veya WorldClock ilerletme yetkisini oluşturamaz.
- GY-07, GY-09'un bölge etkinleştirme/LOD yöneticisini veya ayrıntı seviyeleri arası geçiş mekanizmasını uygulayamaz.

### 3.3 Generation ve Simulation ayrımı

Generation yalnızca dünya başlangıç durumunu üretir:
- prosedürel bitki ve hayvan tür kataloğu,
- tür özellikleri ve tür kimlikleri,
- makro örnekler için başlangıç habitat uygunluğu,
- başlangıç bitki toplulukları,
- başlangıç hayvan popülasyonları,
- başlangıç EcologyState artifact'i ve üretim metadata'sı.

Simulation dünya başladıktan sonraki değişimleri yürütür:
- bitki büyümesi ve biyokütle değişimi,
- hayvan beslenmesi ve tüketim,
- üreme ve ölüm,
- popülasyon kapasitesi ve yoğunluk değişimleri,
- rekabet ve av-avcı etkileşimleri,
- komşu makro örneklere popülasyon yayılımı,
- günlük ve mevsimsel çevre etkileri.

Generation başlangıç durumunu yeniden üretmek için simülasyon kurallarını çalıştırmaz. Simulation her gün yeniden tür kataloğu üretmez.

## 4. Dünya ve ekoloji veri modeli

Bu bölüm mantıksal veri sözleşmesidir. İsimler önerilen C++ tip adlarıdır; mevcut kod tabanının adlandırma ve StrongId düzeniyle uyumlandırılabilir. Bu uyarlama alan sahipliğini veya davranış değişmezlerini değiştiremez.

### 4.1 Tür kimlikleri ve katalog

Önerilen tür kimlikleri:
- \`PlantSpeciesId\`
- \`AnimalSpeciesId\`

Kimlikler mevcut Core StrongId yaklaşımıyla uyumlu, tür kategorileri arasında karışmayacak güçlü türler olmalıdır. Sıfır/geçersiz kimlik açıkça tanımlanır.

\`SpeciesCatalog\` dünya üretimi sırasında bir kez oluşturulur ve World Instance'ın üretim metadata'sına bağlanır. Katalog en azından şunları taşır:
- catalog format/schema version,
- species generator ID/version,
- species configuration schema/version,
- world/seed provenance,
- bitki ve hayvan türlerinin kararlı sıralı kayıtları,
- canonical content hash ve generation metadata hash.

Aynı World Definition, seed, generation configuration ve generator sürümü aynı katalog kimliklerini, sıralamasını ve özelliklerini üretmelidir. Tür kataloğu üretimi, türlerin makro örneklere dağıtımından ayrı Generation aşamalarıdır.

Tür sayısı ve her özellik aralığı sürümlü konfigürasyonla sınırlandırılmalıdır. Sınırsız veya dünya boyutuna kontrolsüz bağlı tür üretimi yasaktır. Tür kimliği, üretim sırasına veya unordered container iterasyonuna bağlı olamaz. Kararlı kimlik üretimi, sabit sıralama ve çakışma tespitiyle doğrulanmalıdır.

### 4.2 PlantSpecies

Her bitki türü en az şu kavramsal özellikleri tanımlar:
- \`PlantSpeciesId\`,
- büyüme formu/kategorisi,
- sıcaklık tolerans aralığı,
- nem/kuraklık tolerans aralığı,
- ışık gereksinimi veya makro ölçekte temsil edilebilen ışık tercihi,
- büyüme katsayısı,
- azami biyokütle/taşıma sınırı,
- üreme/yayılma katsayısı,
- otçullar açısından besin değeri,
- tür tanımı sürümü.

Bu özellikler fiziksel birim iddiası taşımaz. GY-06'nın iklim indeksleriyle uyumlu, sabit noktalı veya açıkça tanımlanmış tamsayı ölçekleri kullanılmalıdır. Tür kataloğunda kayan noktalı değerlerin canonical artifact'e girmesine izin verilmez.

### 4.3 AnimalSpecies

Her hayvan türü en az şu kavramsal özellikleri tanımlar:
- \`AnimalSpeciesId\`,
- trofik rol (otçul, etçil, hepçil gibi),
- sıcaklık ve nem toleransları,
- biyom/habitat tercihleri,
- besin tercihleri ve besin zinciri ilişkileri,
- birey başına değil popülasyon başına uygulanacak normalize besin talebi,
- üreme katsayısı,
- ölüm/mortalite parametreleri,
- popülasyon kapasitesi hesabında kullanılacak çevresel gereksinimler,
- tür tanımı sürümü.

İlk sürümde bireysel yaş, cinsiyet, genetik, kişilik, animasyon veya bireysel ihtiyaç kayıtları tutulmaz.

### 4.4 PlantCommunity

Bitki durumu bireysel bitki nesneleri yerine makro örnek ve bitki türü bazlı topluluk kayıtlarıyla tutulur.

Önerilen alanlar:
- makro örnek adresi veya kararlı makro örnek indeksi,
- \`PlantSpeciesId\`,
- yoğunluk,
- örtülülük,
- biyokütle,
- büyüme/olgunluk durumu,
- sağlık/stres göstergesi.

Yoğunluk, örtülülük ve biyokütle ayrı kavramlardır; tek bir alanda birleştirilemez:
- yoğunluk, ilgili topluluk için normalize edilmiş bolluk göstergesidir;
- örtülülük, makro örnek yüzeyinin bitki topluluğunca kaplanan normalize oranıdır;
- biyokütle, türün ekolojik etkileşimlerde kullanılacak normalize edilmiş kütle/stok göstergesidir.

Bu alanların ölçeği ve geçerli aralıkları artifact schema/config içinde sabitlenir. Topluluk kaydı yalnızca pozitif veya anlamlı biyokütle/yoğunluk taşıyorsa saklanmalı; boş kayıtlar gereksiz bellek tüketmemelidir.

### 4.5 AnimalPopulation

Hayvan durumu bireysel hayvanlar yerine makro örnek/habitat ve tür bazlı popülasyon kayıtlarıyla tutulur.

Önerilen alanlar:
- kararlı \`PopulationId\`,
- \`AnimalSpeciesId\`,
- makro örnek adresi veya habitat adresi,
- popülasyon sayısı,
- taşıma kapasitesi,
- normalize besin talebi veya hesaplanmış dönemsel talep,
- üreme ve ölüm oranı/parametreleri için gerekli durum,
- son başarılı ekoloji güncellemesiyle ilişkili sürümlü durum bilgisi.

Popülasyon sayısı negatif olamaz; kapasite sıfırdan küçük olamaz; kapasite üstü durumlar tanımlı geçiş kuralıyla düzeltilmeli veya açık diagnostic üretmelidir. Popülasyon kimliği, işleme sırasından bağımsız ve kararlı olmalıdır. Bir popülasyonun komşu alana yayılması, kaynak kaydıyla hedef kaydın toplam sayısını koruyan deterministik bir aktarım olarak ele alınır; aynı bireyler iki bölgede sayılmaz.

### 4.6 HabitatSuitability

Habitat uygunluğu biyom kimliğiyle eş anlamlı değildir. Her türün her makro örnekte yaşayabilirliği ayrı değerlendirilir.

Girdiler:
- GY-05 arazi/deniz, yükselti, dağ ve makro coğrafya özellikleri,
- GY-06 biyom sınıfı ve mevsimsel sıcaklık/yağış/kuraklık indeksleri,
- türün sıcaklık, nem, ışık ve habitat toleransları,
- ilgili mevsim ve ekolojik kural sürümü.

Çıktı, tür ve makro örnek için tanımlı bir uygunluk sınıfı veya normalize puan olabilir. Temsil ve ölçek sürümlü olmalı; eşik ve tie-break davranışları deterministik test edilmelidir.

Deniz örnekleri için kara bitkisi toplulukları veya kara hayvanı popülasyonları oluşturulamaz. Deniz ekosistemi ilk sürüm kapsamı değildir. Kapalı havza tek başına sulak alan, su tablası veya kalıcı su kaynağı kanıtı değildir. GY-06 biyom sınıfı habitat girdilerinden yalnızca biridir; biyom etiketi tek başına bütün tür uygunluğunu belirlemez.

İlk sürümde mikrohabitat geometrisi, toprak katmanları, yerel su birikimi, ağaç gölgesi veya hücre ölçekli ışık simülasyonu oluşturulmaz.

## 5. Ekolojik süreç ve etkileşim sözleşmesi

GY-07 ilk sürümünde ekolojik süreçler makro örnek ve tür/popülasyon toplulaştırmaları üzerinden hesaplanır.

### 5.1 Bitki büyümesi

Bitki büyümesi en az şu girdilere bağlı olmalıdır:
- türün büyüme parametreleri,
- makro örneğin mevsimsel sıcaklık ve nem/yağış koşulları,
- habitat uygunluğu,
- mevcut biyokütle/örtülülük/yoğunluk,
- türün azami biyokütle veya topluluk kapasitesi,
- otçulluk ve diğer tüketim baskıları.

Büyüme kapasite sınırını aşamaz. Uygunluk sıfır veya ölümcül koşul düzeyindeyse pozitif büyüme üretilemez. Büyüme ve tüketim sırası tek ve belgelenmiş günlük pipeline içinde sabitlenir.

### 5.2 Hayvan beslenmesi ve tüketim

- Otçul popülasyonlar yalnızca tercih ettikleri ve aynı makro örnekte mevcut olan bitki topluluklarından tüketim yapabilir.
- Etçil popülasyonlar yalnızca tanımlı av türlerinin popülasyonlarından tüketim yapabilir.
- Hepçil davranış, türün sürümlü besin tercihleriyle sınırlandırılır.
- Tüketim, mevcut stoktan fazla olamaz.
- Birden fazla tüketici aynı kaynağa eriştiğinde paylaştırma sırası kararlı olmalı; kayıt/kap sırası sonucu değiştirmemelidir.
- Tüketim sonrası biyokütle veya popülasyon sayısı negatif olamaz.

### 5.3 Rekabet ve popülasyon kapasitesi

Rekabet ilk sürümde aynı habitat/kaynakları paylaşan türler arasında toplulaştırılmış kapasite baskısı olarak temsil edilir. Türler arası katsayılar konfigürasyon/katalog sürümüne bağlı olmalıdır. Bütün türler arasında örtük, sınırsız O(n²) karşılaştırma yapılmamalıdır; yalnızca tanımlı etkileşim ilişkileri değerlendirilmelidir.

Popülasyon kapasitesi habitat uygunluğu ve erişilebilir besin/yaşam koşullarına bağlıdır. Kapasite aşımı; ölüm, yayılım baskısı veya diğer açık kurallarla çözülür. Sonuçlar deterministik ve kütle/sayı muhasebesi bakımından tutarlı olmalıdır.

### 5.4 Üreme ve ölüm

Üreme ve ölüm, günlük güncellemede tür parametreleri, uygunluk, mevcut popülasyon, besin durumu ve kapasite baskısıyla hesaplanır. Kesirli sonuçların birikimi için deterministik tamsayı remainder/accumulator veya eşdeğer kayıpsız bir yöntem kullanılmalıdır; her gün erken yuvarlama yaparak sistematik nüfus kaybı/şişmesi oluşturulamaz.

- Üreme kapasiteyi aşan kontrolsüz nüfus artışı üretemez.
- Ölüm popülasyon sayısını sıfırın altına indiremez.
- Aynı başlangıç durumu ve aynı günlük girdiler aynı doğum/ölüm sonuçlarını üretmelidir.
- Sıfıra inen popülasyonların kayıttan silinme veya tarihçe için tutulma kuralı açıkça belirlenmelidir; silme kararlı olmalıdır.

### 5.5 Komşu habitatlara yayılım

Popülasyon hareketi \`adjacent\` kararıyla sınırlandırılmıştır:
- Yalnızca GY-05/ADR-0008'in dört-komşulu (north/east/south/west) komşuluk sözleşmesi kullanılır.
- Çapraz/diagonal temas komşuluk sayılmaz.
- Dünya sınırından wraparound yapılmaz.
- Hedef makro örnek kara olmalı ve ilgili tür için yeterli habitat uygunluğuna sahip olmalıdır.
- Uygun hedefler kararlı adres sırasıyla değerlendirilir.
- Kaynak popülasyondan hedefe aktarılan miktar, kaynakta azaltılır; toplam popülasyon muhasebesi korunur.
- Bir gün içinde zincirleme sınırsız çoklu sıçrama yapılmaz. Günlük hareketin bir adım/komşuluk sınırı açıkça korunur.
- İlk sürümde mevsimsel göç, uzak mesafe göç, rota bulma, bireysel hareket veya oyuncu tarafından yönlendirilen hareket yoktur.

Bitki yayılımı da yalnızca tanımlı komşu makro örnekler ve türün üreme/yayılma koşullarıyla sınırlıdır; ilk sürümde rüzgârla küresel tohum taşınması veya uzak mesafeli dispersal simüle edilmez.

## 6. Güncelleme modeli ve dünya zamanı

### 6.1 Günlük temel güncelleme

\`hybrid\` güncelleme modelinin temel adımı bir oyun günüdür. Günlük ekoloji adımı:
- WorldClock/WorldCalendar üzerinden belirlenen gün sınırında tetiklenir,
- yalnızca bir kez ilgili gün için commit edilir,
- bitki büyümesi, tüketim, üreme/ölüm, kapasite ve komşu yayılım kurallarını tanımlı sabit sırayla işler,
- son işlenen dünya günü/tick bilgisini idempotent biçimde korur.

Bir oyun günü 5.184.000 WorldTick'tir. 60 Hz ana simülasyon tick'i, ekolojinin saniyede 60 kez çalışacağı anlamına gelmez. Ekoloji yalnızca tanımlı günlük/mevsimsel zaman sınırlarında güncellenir.

### 6.2 Mevsimsel yeniden değerlendirme

Mevsimsel güncelleme WorldCalendar'ın mevsim geçişi sınırlarında yapılır. Standart takvimde mevsimler ay bloklarıyla belirlenir; GY-07 takvim hesabını kopyalamaz, WorldCalendar'ın sunduğu mevsim/geçiş bilgisini tüketir.

Mevsimsel adım en az:
- tür/habitat uygunluğunu yeni mevsimsel ClimateBiomes girdileriyle yeniden değerlendirir,
- taşıma kapasitesini günceller,
- mevsimsel koşullar nedeniyle geçersizleşen habitatları işaretler,
- günlük süreçlerin kullanacağı cache/uygunluk durumunu yeniler.

Mevsimsel güncelleme, günlük süreçlerin yerine geçmez ve aynı mevsim için gereksiz yere tekrar çalıştırılmaz. Günlük ve mevsimsel güncellemelerin aynı tick'te çakışması halinde yürütme önceliği açıkça sabitlenir; mevsimsel uygunluk/kapasite güncellemesi o günün ekolojik günlük hesabından önce uygulanır.

### 6.3 Tek zaman otoritesi ve time-skip

- WorldClock tek dünya zamanı otoritesidir; yalnızca SimulationRuntime ilerletir.
- Ekoloji WorldClock'u okuyabilir, fakat değiştiremez.
- Ekoloji kendi gerçek zaman sayacını, tick kaynağını veya bağımsız takvimini tutamaz.
- Pause sırasında günlük/mevsimsel ekoloji ilerlemez.
- TimeSkipController zaman atlamasında günlük ve mevsimsel sınırlar atlanamaz.
- Normal simülasyonda bir günlük aralığı işleyen kurallar ile time-skip sırasında aynı aralığı işleyen kurallar aynı sonucu üretmelidir.
- İlk sürümde günlük adımlar sıralı ve eksiksiz işlenir. Birden çok günü tek toplu hesapla atlama, ancak günlük pipeline ile eşdeğerliği test ve kanıtla gösterilmiş, sürümlü bir optimizasyon olarak daha sonra kabul edilebilir.
- Kritik olay/time-skip kesilme politikası ADR-0005/ADR-0006'daki \`critical\` kuralına tabidir. Ekolojik olaylar kendiliğinden time-skip kesme yetkisi kazanmaz; yalnızca mevcut olay sınıflandırması kritik kabul ederse kesilebilir.

### 6.4 Deterministik günlük pipeline

Günlük pipeline en az aşağıdaki mantıksal sırayı korumalıdır:
1. Gün/takvim sınırı ve ilgili mevsimsel değişimlerin doğrulanması.
2. Mevsimsel uygunluk/kapasite güncellemesi gerekiyorsa uygulanması.
3. Gün başı ekoloji durumunun kararlı snapshot/çalışma görünümünün hazırlanması.
4. Bitki büyümesi ve kaynak üretimi.
5. Bitki/hayvan beslenmesi ve tüketim.
6. Rekabet ve kapasite baskısı.
7. Üreme ve ölüm.
8. Komşu habitatlara yayılım/aktarım.
9. Aralık, kapasite, stok ve muhasebe invariant doğrulaması.
10. EcologyState ve son işlenen gün bilgisinin tek commit sınırında yayımlanması.

Bu sıra, günlük hesap içinde aynı kaynağın iki kez tüketilmesini veya bir sistemin gün içindeki işlem sırasına bağlı olarak farklı sonuç üretmesini önler. Uygulama, prepare/evaluate ve validate/commit ayrımını mevcut SimulationPipeline hata sözleşmesiyle uyumlu kurmalıdır. Commit başarısızlığında kısmi dünya durumu veya kısmi WorldClock ilerlemesi bırakılamaz.

## 7. Determinizm, RNG ve artifact sözleşmesi

### 7.1 RNG domain ayrımı

GY-04'ün sürümlü seed/stream türetme mekanizması kullanılır. Önerilen bağımsız GY-07 domain adları:
- \`stage7.ecology.species.v1\`
- \`stage7.ecology.plants.v1\`
- \`stage7.ecology.animals.v1\`
- \`stage7.ecology.distribution.v1\`

Her domain yalnızca kendi sorumluluk alanını etkiler. Tür kataloğuna yeni RNG tüketimi eklemek, başlangıç bitki dağılımını veya hayvan dağılımını değiştiremez. Bir domain'in tüketim sırası, örnek sırası ve sürümü açıkça sabitlenmelidir. RNG gerektirmeyen saf dönüşümlerde RNG kullanılmaz. Global RNG veya sistem yürütme sırasına bağlı rastgelelik yasaktır.

### 7.2 Kararlı sıralama

- Makro örnekler GY-05 row-major sırasıyla işlenir.
- Tür kayıtları kararlı tür kimliği sırasıyla işlenir.
- Topluluk ve popülasyon kayıtlarının işlem sırası açıkça tanımlanır.
- Komşu örnekler sabit dört-yön sırasıyla veya ADR-0008'in kararlı adres sırasıyla değerlendirilir; bir tek sıra seçilip testlerle sabitlenir.
- unordered container iterasyon sırası canonical sonuç veya simülasyon sonucu belirleyemez.
- Tamsayı bölme, yuvarlama, remainder dağıtımı ve taşma davranışı açıkça tanımlanır.

### 7.3 Sayısal güvenlik

- GY-06'nın sabit nokta/deterministik matematik yaklaşımı izlenir.
- Fiziksel sıcaklık, yağış, alan, mesafe veya kütle birimi varsayılmaz.
- Her alanın ölçeği, signedness'i, geçerli aralığı ve yuvarlama kuralı tanımlanır.
- Çarpma, toplama, bölme, kapasite hesabı ve allocation boyutları taşma kontrollü yapılır.
- Sessiz integer wraparound, tanımsız signed overflow, NaN/Infinity veya platforma göre farklılaşan floating-point canonical değerleri yasaktır.
- Geçersiz config, bozuk artifact, kapasite ihlali veya taşma açık Diagnostic/Result ile raporlanır.

### 7.4 Ecology artifact ve save/load

Generation çıktısı sürümlü \`Ecology\` veya \`EcologyState\` typed artifact'i olarak sunulur. En azından:
- WorldId ve WorldBounds referansı,
- MacroGeography ve ClimateBiomes artifact kimlik/sürüm/hash referansları,
- catalog/schema/generator/config sürümleri,
- makro grid boyutları ve örnek sırası,
- tür katalog referansı,
- başlangıç topluluk ve popülasyon kayıtları,
- canonical content hash ve generation metadata hash

taşınmalıdır.

Canonical serialization GY-04/GY-06 düzeniyle uyumlu olmalı: sabit genişlikli tamsayılar, açık enum kodları, sabit alan sırası, little-endian kodlama ve açık uzunluklar. Struct belleğinin ham kopyası veya pointer değeri yazılmaz. Content hash ekoloji durum içeriğini; metadata hash seed, upstream artifact, config ve generator sürümlerini kapsar.

Simülasyon devam durumu save/load kapsamına alındığında en az son işlenen gün, son işlenen mevsim geçişi, kesirli üreme/ölüm remainder'ları, gerekli RNG stream durumları, kararlı popülasyon kimlikleri ve artifact/schema sürümleri korunmalıdır. Yükleme sonrası aynı günlük güncelleme ikinci kez uygulanamaz. GY-07 mevcut save/load altyapısını yeniden tasarlamaz; gerekli entegrasyon kapsamı ve mevcut persistence sınırı uygulama başlangıç denetiminde doğrulanır.

## 8. Performans ve bellek sözleşmesi

Performans GY-07'nin temel mimari kısıtıdır. Büyük dünya ölçeğinde tüm makro örnekleri ve tüm türleri her oyun gününde ayrıntılı taramak kabul edilebilir varsayım değildir.

### 8.1 Temel maliyet kuralları

1. 60 Hz ana simülasyon frekansını ekoloji güncelleme frekansı olarak kullanma. Günlük ve mevsimsel işlemler yalnızca ilgili zaman sınırlarında çalışır.
2. Boş, deniz, uygun olmayan veya değişmemiş örnekler gereksiz ayrıntılı hesaplamaya alınmamalıdır.
3. Her gün bütün makro örnek × bütün türler Cartesian çarpımını tarama. Sadece mevcut topluluk/popülasyon kayıtları ve gerekli adaylar üzerinde çalış.
4. Tür tanımları immutable katalogda tek kez saklanmalı; topluluk/popülasyon kayıtları tür ID'siyle referans vermeli, tür verisini kopyalamamalıdır.
5. Aynı habitat uygunluğu girdileri değişmediyse uygunluk tekrar hesaplanmamalı; dirty/version takibi veya eşdeğer cache invalidation kullanılmalıdır.
6. Popülasyon sayısı üzerinden birey başına döngü kurulamaz. Üreme, ölüm, tüketim ve kapasite toplulaştırılmış aritmetik kullanmalıdır.
7. Aynı dünya boyutunda birden çok tam boyutlu geçici alan kopyası tutulmamalı; geçici tamponlar kontrollü ve yeniden kullanılabilir olmalıdır.
8. Sıralama ve etkileşim adayları gereksiz O(n²) taramalardan kaçınacak şekilde indekslenmelidir.
9. İlk uygulama deterministik tek iş parçacıklı olmalıdır. Paralelleştirme, profil ölçümü ve veri sahipliği/sonuç deterministikliği kanıtlanmadan yapılmaz.
10. Performans optimizasyonu normal akış/time-skip eşdeğerliğini veya canonical deterministikliği bozamaz.

### 8.2 Benchmark profilleri

GY-05/06 ile karşılaştırılabilirlik için aynı makro profiller kullanılır:

| Profil | Boyut | Makro örnek sayısı |
|---|---:|---:|
| Small | 128 × 64 | 8.192 |
| Medium | 512 × 256 | 131.072 |
| Large | 2048 × 1024 | 2.097.152 |

Her profilde en az şu senaryolar ölçülür:
- tür kataloğu oluşturma süresi ve belleği,
- başlangıç ekoloji dağıtımı süresi ve belleği,
- bir günlük ekoloji güncellemesi,
- mevsimsel uygunluk/kapasite yeniden değerlendirmesi,
- uzun süreli simülasyon (en az 360 oyun günü; üreme/ölüm ve kayıt sayısı kararlılığı dahil),
- time-skip ile aynı gün aralıklarını işleme,
- boş/seyrek ve yoğun ekoloji kayıtları.

Raporlanacak metrikler:
- duvar saati süresi (ölçüm ortamı ve build türüyle),
- tepe süreç belleği/RSS (platform sağlıyorsa),
- EcologyState ve SpeciesCatalog canonical byte boyutları,
- aktif topluluk/popülasyon kayıt sayısı,
- işlenen örnek/kayıt sayısı,
- günlük ve mevsimsel adım başına işlem maliyeti,
- uzun koşuda kayıt sayısı/bellek büyüme eğilimi.

### 8.3 Bellek bütçesi ve kabul yaklaşımı

GY-05'in 256 MiB ölçüm tavanı GY-07 için otomatik olarak geçerli değildir; GY-06'nın ölçülen tepe belleği de GY-07'ye ait bir sonuç değildir. GY-07 kendi gerçek tepe bellek ölçümünü üretmelidir.

4 GiB hedef makine tasarım kısıtı olarak korunur. Uygulama başlamadan önce mevcut dünya/iklim artifact'leri ve uygulama temel belleği dikkate alınarak GY-07'ye ayrılabilecek bellek bütçesi belgelenmelidir. Large profil bu bütçeyle ölçülmeli; bellek tavanı aşılırsa aşama kapatılamaz. CI zamanları için ölçüm tabanı oluşmadan uydurma milisaniye eşiği konulmaz; ilk ölçümler baseline olarak kaydedilir ve belirgin regresyonlar raporlanır.

### 8.4 Beklenen ölçek davranışı

Maliyet, makro örnek sayısından çok aktif ekoloji kayıtları ve etkileşim sayısıyla ilişkili olmalıdır. Boş veya ekolojik olarak etkin olmayan bir örnek, her gün tüm tür kataloğunu taramaya zorlamamalıdır. Yoğun dünya profili worst-case yükü görünür kılmalı; ortalama seyrek dünya sonucu tek başına performans kabulü sayılmamalıdır.

## 9. Kapsam dışı

GY-07 ilk sürümünde aşağıdakiler uygulanmaz:
- bireysel bitki veya hayvan actor'leri,
- bireysel hayvan AI'sı, pathfinding, animasyon ve oyuncu etkileşimi,
- GY-09 LOD/region activation/deactivation ve ayrıntı seviyeleri arası reconciliation,
- mevsimsel/uzak mesafeli hayvan göçü ve çok adımlı rota bulma,
- genetik, evrim ve türleşme,
- hastalık/epidemiyoloji ve parazit simülasyonu,
- ayrıntılı enerji metabolizması ve bireysel yaşam döngüsü,
- tarım, evcilleştirme, avcılık gameplay sistemleri,
- mikrohabitat, hücre ölçekli bitki örtüsü, toprak profili ve mikroklima,
- deniz ekosistemleri ve sucul canlılar,
- atmosfer, hidrodinamik, nehir debisi, erozyon ve taşkın,
- yeni dünya üretim grafiği/RNG altyapısı,
- genel amaçlı paralel simülasyon altyapısı,
- renderer, UI veya görsel efekt entegrasyonu.

Bu maddeler gelecekteki aşamalara bırakılmıştır; GY-07 kabulünü genişletmek için örtük biçimde eklenemez.

## 10. Önerilen modül ve dosya yerleşimi

Aşağıdaki düzen mantıksal sınır önerisidir; uygulama öncesi mevcut repo hedefleri, klasörleri ve adlandırması denetlenmelidir. Mevcut modül yapısı uygunsa korunur; sırf bu listeye uymak için çalışan kod taşınmaz.

\`\`\`text
eldoria::ecology
  species/
    PlantSpecies
    AnimalSpecies
    SpeciesCatalog
  PlantCommunity
  AnimalPopulation
  HabitatSuitability
  EcologicalInteraction
  EcologicalRules
  EcologyState

eldoria::generation
  SpeciesCatalogGeneration
  EcologyGeneration

eldoria::simulation
  EcologySimulationSystem
  DailyEcologyUpdate
  SeasonalEcologyUpdate
\`\`\`

Dosya adları için olası gruplama:
- ecology tür/veri tipleri ve katalog,
- habitat uygunluğu,
- bitki toplulukları,
- hayvan popülasyonları,
- ekolojik etkileşim/kurallar,
- başlangıç Generation aşamaları,
- günlük ve mevsimsel Simulation sistemleri,
- birim, deterministik, entegrasyon ve performans testleri.

Mevcut CMake hedefleri genişletilir. Yeni test framework, ikinci GenerationGraph veya bağımsız RNG kütüphanesi eklenmez.

## 11. Uygulama öncesi denetim

Kod değişikliğinden önce tek bir başlangıç denetimi yapılmalıdır:
- doğru kod çalışma dalı ve HEAD doğrulanır; mimari belge dalı ile kod çalışma dalı karıştırılmaz,
- GY-04 GenerationContext/Graph ve domain RNG API'leri incelenir,
- GY-05 MacroGeography veri tipleri, örnek adresleme ve komşuluk API'leri okunur,
- GY-06 ClimateBiomes veri tipleri, sabit nokta ölçekleri ve artifact/hash API'leri okunur,
- WorldClock, WorldCalendar ve SimulationPipeline günlük/mevsimsel sınırları nasıl sağlıyor doğrulanır,
- mevcut persistence/save-load entegrasyonunun ekoloji devam durumunu nasıl kapsayabileceği belirlenir,
- CMake/test klasör düzeni, CI workflow'ları ve benchmark araçları envanterlenir,
- mevcut test/CI başlangıç durumu kaydedilir,
- mevcut çalışan kod yeniden yazılmadan GY-07 için gerekli en küçük entegrasyon yüzeyi belirlenir.

Denetim sonunda gerçek API ve dosya yolları raporlanır. Bu sözleşmedeki mantıksal tip adları mevcut API varmış gibi sunulamaz.

## 12. Test ve doğrulama planı

### 12.1 Tür kataloğu ve Generation

- aynı seed/config/generator sürümü aynı tür sayısı, ID, sıralama ve özellikleri üretir;
- farklı seed'ler tanımlı kapsamda farklı katalog üretebilir;
- tür kimlikleri benzersizdir ve kararlı sıralanır;
- config sınırları, sıfır/taşma/çelişkili aralıklar reddedilir;
- RNG domain isolation testleri tür üretiminin bitki/hayvan dağılım akışlarını etkilemediğini doğrular;
- katalog ve Ecology artifact canonical bytes/hash golden fixture'larla doğrulanır.

### 12.2 Habitat ve başlangıç dağılımı

- GY-05 kara/deniz ve makro adresleri doğru tüketilir;
- GY-06 mevsimsel iklim ve biyom girdileri habitat uygunluğuna etki eder;
- aynı biyomda farklı türler farklı uygunluk alabilir;
- deniz örneklerinde kara topluluğu/popülasyonu oluşturulamaz;
- kapalı havza tek başına sulak alan/uygun habitat üretmez;
- aynı girdiler aynı uygunluk ve başlangıç dağılımını verir;
- komşuluk ve dünya sınırı davranışı ADR-0008 ile eşleşir.

### 12.3 Ekolojik süreçler

- bitki büyümesi biyokütle/kapasite sınırlarını aşmaz;
- uygun olmayan habitatta pozitif büyüme gerçekleşmez;
- otçulluk bitki stokunu doğru azaltır;
- avcılık yalnızca tanımlı av ilişkilerini etkiler;
- rekabet/kapasite baskısı deterministik ve sınırlandırılmıştır;
- üreme ve ölüm negatif veya kapasite dışı nüfus üretmez;
- remainder/accumulator uzun koşuda kesirli hesap kaybını kontrol eder;
- aynı kaynağı paylaşan tüketicilerde sonuç işlem/container sırasına bağlı değildir;
- popülasyon yayılımı yalnızca komşu ve uygun hedeflere gider;
- kaynak-hedef aktarımında toplam popülasyon muhasebesi korunur;
- diagonal, dünya dışı ve wraparound komşular reddedilir.

### 12.4 Zaman ve eşdeğerlik

- günlük güncelleme yalnızca WorldCalendar/WorldClock gün sınırında bir kez çalışır;
- mevsimsel yeniden değerlendirme yalnızca mevsim geçişinde bir kez çalışır;
- aynı tick'te mevsimsel güncelleme günlük güncellemeden önce uygulanır;
- pause ekolojik durumu ilerletmez;
- ekoloji WorldClock'u değiştiremez;
- time-skip ve normal akış aynı gün aralığında aynı canonical EcologyState üretir;
- tekrarlanan güncelleme aynı gün için idempotent reddedilir/atlanır;
- pipeline hata/commit senaryosunda kısmi ekoloji veya zaman ilerlemesi oluşmaz;
- save/load sonrası günlük remainder, son işlenen gün ve RNG durumu korunur.

### 12.5 Regresyon, CI ve kalite

- GY-04 GenerationGraph/RNG testleri,
- GY-05 MacroGeography testleri,
- GY-06 ClimateBiomes testleri,
- Core, World, Simulation ve WorldClock regresyonları

çalıştırılır. Zorunlu CI matrisi:
- Ubuntu Debug,
- Ubuntu Release,
- Windows MSYS2 UCRT64 Debug,
- Windows MSYS2 UCRT64 Release.

Mevcut CMake, Catch2/CTest, clang-format ve clang-tidy kontrolleri repo workflow'larına göre doğrulanır. Bir kontrol gerçekten çalışmıyorsa başarılıymış gibi raporlanamaz. Ruff, bu C++ aşaması için eklenmez.

## 13. GY-07 kabul ölçütleri

GY-07 ancak aşağıdaki ölçütlerin tamamı kanıtlandığında kabul edilebilir:

1. **Onaylı kararlar:** community/population/macro/procedural/adjacent/hybrid seçimleri uygulamada korunmuştur.
2. **Tür kataloğu determinizmi:** aynı seed/config/version aynı katalog ve kararlı tür kimliklerini üretir.
3. **Tür kimliği güvenliği:** bitki ve hayvan tür kimlikleri güçlü, benzersiz ve kategori bazında karışmaz.
4. **Makro sahipliği:** her bitki topluluğu GY-05 makro örneğine bağlıdır.
5. **Makro sahipliği:** her hayvan popülasyonu GY-05 makro örneğine bağlıdır.
6. **Habitat girdileri:** habitat uygunluğu GY-05 coğrafya ve GY-06 iklim/biyom verilerini birlikte kullanır.
7. **Bitki süreci:** büyüme, biyokütle, örtülülük ve kapasite invariant'ları testlidir.
8. **Hayvan süreci:** beslenme, üreme ve ölüm kuralları testlidir.
9. **Etkileşimler:** otçulluk, avcılık ve tanımlı rekabet ilişkileri deterministik olarak çalışır.
10. **Ekolojik sınırlar:** popülasyon kapasitesi, stok ve sayısal aralık ihlalleri önlenir.
11. **Komşu yayılım:** hareket yalnızca uygun dört-komşu makro örneklere yapılır; muhasebe korunur.
12. **Günlük zaman:** günlük güncelleme WorldClock/WorldCalendar ile tetiklenir; bağımsız saat yoktur.
13. **Mevsimsel zaman:** mevsim geçişi uygunluk/kapasite yeniden değerlendirmesini deterministik tetikler.
14. **Pause/time-skip:** pause ilerletmez; time-skip günlük aralıkları atlamaz.
15. **Eşdeğerlik:** normal akış ve time-skip aynı aralık için aynı canonical ekoloji durumunu üretir.
16. **Generation/Simulation ayrımı:** başlangıç üretimi ile canlı simülasyon sorumlulukları ve bağımlılık yönleri ayrıdır.
17. **Deterministik artifact:** canonical serialization/hash, golden fixture ve platformlar arası eşitlik doğrulanır.
18. **Regresyon:** GY-04, GY-05, GY-06, Core, World ve zaman çekirdeği testleri geçer.
19. **CI:** Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release işlerinin tamamı başarılıdır.
20. **Performans:** small/medium/large profillerde katalog, başlangıç dağılımı, günlük, mevsimsel ve uzun koşu ölçülmüştür.
21. **Bellek:** tepe bellek ve canonical artifact boyutu raporlanmış, GY-07 için onaylanan bellek bütçesi aşılmamıştır.
22. **Uzun koşu:** en az 360 oyun günlük simülasyonda sayısal kararlılık, kayıt büyümesi ve deterministik tekrar doğrulanmıştır.
23. **Dokümantasyon:** mimari sözleşme, uygulama/kabul kaydı, test ve benchmark kanıtları günceldir.

Bu ölçütlerden biri eksikse GY-07 tamamlanmış sayılmaz ve GY-08'e geçiş yapılmaz. Ölçütleri karşılamak için kapsam dışı sistemler sessizce eklenemez.

## 14. Aşama yönetişimi ve değişiklik kontrolü

- ADR-0006'nın aşama sırası, tek bütünleşik teslimat, kabul kapıları ve kanıt raporlama kuralları geçerlidir.
- GY-07 uygulaması onaylı kod çalışma dalında yapılır; bu mimari belge yalnızca \`docs/foundation\` dalında tutulur.
- \`main\` dalına doğrudan yazılmaz; kullanıcı talimatı olmadan dal değiştirilmez, yeni dal açılmaz, merge/rebase/force-push yapılmaz.
- Önceki aşamaların kabul edilmiş API ve artifact sözleşmeleri kanıt olmadan yeniden yazılmaz.
- Sözleşmede tanımlı davranışı değiştiren her değişiklik uygulamadan önce kullanıcıya açıklanır ve gerekirse ADR/sürümleme güncellenir.
- Uygulama sırasında her kapı için dosyalar, testler, gerçek CI sonuçları, benchmark ve açık riskler raporlanır.
- Bağımsız denetim yapılmadıysa bağımsız denetim yapılmış gibi gösterilmez.

## 15. Bağlayıcı referanslar

- [Geliştirme Yol Haritası](../roadmap/development-roadmap.md)
- [ADR-0001 — Bölgesel Dünya Modeli](../decisions/ADR-0001-regional-world-model.md)
- [ADR-0002 — Hibrit Dünya Simülasyonu](../decisions/ADR-0002-hybrid-world-simulation.md)
- [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
- [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)
- [ADR-0008 — Makro Coğrafya Sözleşmeleri](../decisions/ADR-0008-macro-geography-contracts.md)
- [ADR-0009 — İklim ve Biyom Üretim Sözleşmesi](../decisions/ADR-0009-climate-biome-generation.md)
- [Prosedürel Üretim Çekirdeği Uygulama Kaydı](procedural-generation-core-implementation.md)
- [Makro Coğrafya Üretimi](macro-geography-generation.md)
- [GY-06 Mimari Planı](stage-6-climate-biomes-plan.md)
- [GY-06 Kabul Kaydı](stage-6-climate-biomes-acceptance.md)
- [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma](world-time-core-complete.md)

## 16. Sözleşme sınırı

Bu belge GY-07'nin onaylanmış teknik hedefini ve kabul koşullarını tanımlar; henüz uygulanmış kod, test, benchmark veya CI sonucu iddiasında bulunmaz. Gerçek C++ tipleri, dosya yolları, mevcut API uyarlamaları ve performans sonuçları uygulama öncesi denetim ve uygulama/kabul kayıtlarında kanıtlanmalıdır. Bu sözleşmede sayısal katsayı veya fiziksel birim belirlenmemiş olması, uygulamada keyfî ve belgesiz değer kullanılabileceği anlamına gelmez: gerekli ölçekler ve parametre aralıkları sürümlü konfigürasyonla tanımlanıp test edilmelidir.
