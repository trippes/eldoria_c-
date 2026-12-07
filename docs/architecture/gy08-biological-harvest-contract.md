# GY-08 — GY-07 Biyolojik Hasat Sözleşmesi Taslağı

- Branch: `feature/kaynaklar-ve-dogal-donguler`
- Durum: **Tasarım sözleşmesi; uygulama ve kabul değildir.**
- İlgili denetim: `docs/architecture/gy08-gy07-harvest-bridge-audit.md`
- Kapsam: GY-07 ekoloji durumundan GY-08 biyolojik doğal kaynak stoklarına güvenli, deterministik ve kayıpsız aktarım.

## 1. Mevcut veri modelinin sınırları

GY-07 `PlantCommunity::biomass` alanı `uint32_t` değeridir. `PlantSpecies::biomass_capacity` aynı ekoloji modelindeki üst sınırı tanımlar. Bu alanların mevcut sözleşmesinde kg, ton veya GY-08 `biomass-unit` karşılığı tanımlı değildir. Dolayısıyla bunlar henüz fiziksel kütle birimi olarak yorumlanamaz.

`PlantSpecies::forage_value_ppm` 0..1.000.000 aralığında doğrulanan normalize edilmiş bir tür niteliğidir. Mevcut üretim kodu bunu hasat verimine veya ürün dönüşüm oranına çevirmemektedir. Bu nedenle doğrudan yield katsayısı olarak kullanılamaz.

`AnimalPopulation::count` birey sayısıdır. Hayvan türü başına canlı ağırlık, kesim verimi, yağ/kemik/deri/yün oranı mevcut katalogda tanımlı değildir. Birey sayısını kütle veya ürün stokuna çevirmek yasaktır.

GY-07 tür kataloğu dünya seed'inden prosedürel üretildiği için tür kimlikleri de dünya seed'ine bağlıdır. Sabit bir tür ID listesi varsayılmamalıdır; eşleme her dünyanın doğrulanmış `SpeciesCatalog` içeriğine bağlanmalıdır.

## 2. Kaynak kimliği kapsamı

GY-08 katalog kimlikleri değişmez kalır. Aşağıdaki biyolojik kaynaklar bu sözleşmenin hedef kümesidir:

| Kaynak kimliği | Mevcut stok birimi | Gerekli kaynak ailesi |
|---|---|---|
| `BIO_ANIMAL_BIOMASS` | biomass-unit | Hayvansal biyokütle |
| `BIO_ANIMAL_FAT` | biomass-unit | Hayvansal yağ |
| `BIO_BONE` | biomass-unit | Kemik |
| `BIO_EDIBLE_PLANTS` | biomass-unit | Yenilebilir bitki |
| `BIO_FIBER` | biomass-unit | Bitkisel lif |
| `BIO_FUNGI` | biomass-unit | Mantar |
| `BIO_HIDE` | biomass-unit | Ham deri |
| `BIO_MARINE_BIOMASS` | biomass-unit | Deniz biyokütlesi |
| `BIO_PLANT_BIOMASS` | biomass-unit | Bitkisel biyokütle |
| `BIO_REEDS` | biomass-unit | Kamış/saz |
| `BIO_RESIN` | biomass-unit | Reçine |
| `BIO_WILD_FRUIT` | biomass-unit | Yabani meyve |
| `BIO_WOOD` | biomass-unit | Odunsu biyokütle |
| `BIO_WOOL` | biomass-unit | Yün |

Bu tablo eşleme veya verim oranı tanımlamaz. Her kaynak için uygun tür ailesi ve ölçülebilir verim verisi ayrıca doğrulanmalıdır.

## 3. Gerekli sürümlü veri sözleşmesi

Hasat eşleme kataloğu en az şu alanları taşımalıdır:

- schema_version ve generator/catalog compatibility version;
- kaynak türü: bitki veya hayvan;
- dünya tür kataloğundaki tam tür kimliği;
- hedef ResourceTypeId;
- girdi ölçü birimi ve çıktı stok birimi;
- rasyonel dönüşüm oranı (pay/payda; kayan nokta kullanılmaz);
- hasat edilebilir pay / sürdürülebilir kesim sınırı;
- kuralın sürümü ve deterministik canonical hash'i.

Bir fiziksel biyokütle havuzunun aynı hasat işleminde birden fazla kaynak kimliğine tahsis edilen toplam payı 1'i aşamaz. Birden fazla yan ürün üretilecekse her yan ürünün kütle dengesi açıkça tanımlanmalı; aynı girdi kütlesi iki kez tam değerle yazılamamalıdır.

## 4. Birim kararı ön koşulu

Uygulama öncesinde GY-07 bitki biyokütlesi için açık bir temel birim belirlenmelidir. Birim, ölçek, yuvarlama ve taşma davranışı schema/version ile sabitlenmelidir. GY-08 `biomass-unit` ile birebir aynı olduğu varsayılmamalıdır.

Hayvan ürünleri için tür başına bireyden ürün kütlesine dönüşüm tanımlanmalıdır. Bu veri bulunmadığı sürece hayvan sayısından BIO kaynak stoğu üretilmemelidir.

Birimler arasında dönüşüm yalnızca tamsayı/rasyonel aritmetik ile yapılmalı; kalan kesir deterministik biçimde taşınmalı veya açıkça tanımlanmış yuvarlama kuralıyla ele alınmalıdır.

## 5. Atomik hasat işlemi

Hasat işlemi EcologyState ve NaturalResourceWorld üzerinde tek bir mantıksal transaction olmalıdır:

1. Her iki mevcut state ve katalog/eşleme sürümleri doğrulanır.
2. İstenen sample, tür, kaynak ve miktarlar doğrulanır.
3. EcologyState ve NaturalResourceWorld kopyaları üzerinde hasat hesaplanır.
4. Bitki biomass azalması veya hayvan count azalması ile üretilen kaynak miktarı aynı işlem kaydında dengelenir.
5. Kaynak kapasitesi, stok sıralaması, overflow, birim ve taşma kontrolleri staged kopyalarda yapılır.
6. Her iki staged state doğrulanır.
7. İki state de yalnızca bütün kontroller başarılıysa birlikte commit edilir.

Herhangi bir hata halinde iki orijinal state de byte-for-byte / canonical-hash düzeyinde değişmeden kalmalıdır. Ecology tarafında önce azaltıp kaynak ledger'ına sonra yazmak veya tersini yapmak kabul edilmez.

## 6. Determinizm ve kayıt

- Eşleme kataloğu sıralı ve canonical olmalıdır.
- Hasat emirleri sample index, species ID ve ResourceTypeId ile canonical sıraya alınmalıdır.
- Hasat kaydı girdi miktarını, çıktı miktarını, kalan/atık miktarını, kural sürümünü ve işlem sırasını taşımalıdır.
- Aynı başlangıç state'i, kataloglar ve emir dizisi aynı sonuç hash'lerini üretmelidir.
- Save/load, ecology state, resource state ve hasat ledger'ını tutarlı bir snapshot sınırında saklamalıdır.

## 7. Zorunlu test matrisi

- Her kaynak eşlemesinin geçerli katalog kimliğine bağlanması.
- Bilinmeyen tür/kaynak, uyumsuz birim ve geçersiz oran reddi.
- Aynı biyokütle havuzunun çift tahsisinin reddi.
- Kesirli dönüşüm ve remainder deterministikliği.
- Yetersiz bitki biyokütlesi / yetersiz hayvan bireyi.
- Kaynak kapasitesi, overflow ve integer sınırları.
- Her hata durumunda EcologyState ve NaturalResourceWorld değişmezliği.
- Başarılı hasat sonrası kütle dengesi ve ledger tutarlılığı.
- Tekrarlı çalıştırma ve farklı emir sıralarının canonical eşdeğerliği.
- Save/load sonrası ecology-resource-harvest bütünlüğü.
- Günlük ekoloji döngüsü ve kaynak döngüsünün aynı gün için çift uygulama yapmaması.

## 8. Uygulama sırası ve kapatma ölçütü

1. GY-07 biyokütle temel birimini ve animal yield veri kaynağını karara bağla.
2. Tür-kaynak eşleme kataloğunu ve sürümlü canonical hash'ini uygula.
3. İki state'i birlikte staged eden atomik hasat API'sini uygula.
4. Test matrisini ve persistence bütünlüğünü tamamla.
5. Ancak bundan sonra ilgili biyolojik provider'ları tek tek etkinleştir.
6. Mevsimsel yenilenme ve doğal kayıp kurallarını katalog sahipliğinde tanımla.

Bu ön koşullar tamamlanana kadar 14 biyolojik provider `blocked_missing_ecology_harvest_provider` durumunda kalır. Bu durum GY-08'in kaynak kataloğunu eksik yapmaz; biyolojik stok üretiminin henüz güvenli biçimde bağlanmadığını ifade eder.

## 9. Kapsam dışı

Hasat edilmiş ham kaynakların işlenmesi, rafinasyonu, zanaat/imalat tarifleri ve ticari ürünlere dönüşümü bu sözleşmenin dışındadır. Bunlar daha sonraki üretim/ekonomi sistemlerine aittir.
