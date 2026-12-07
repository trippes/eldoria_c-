# GY-08 — Evrensel Doğal Kaynak Kataloğu v1.0

- Aşama: GY-08 — Kaynaklar ve Doğal Döngüler
- Belge durumu: Teknik sözleşmeyle uyumlu katalog önerisi; uygulama aktivasyon listesi değildir.
- Mimari referans dalı: `docs/foundation`
- Bağlayıcı üst sözleşme: `docs/architecture/stage-8-natural-resources-cycles-contract.md`
- Katalog sürümü: `1.0.0`
- Kaynak türü sayısı: 48
- Kategori sayısı: 6

## 1. Amaç ve normatif sınır

Bu belge GY-08'in evrensel doğal kaynak türü kümesini tanımlar. Katalog tüm dünya seed'lerinde aynı kaynak türü kimliklerini ve tanımlarını sunar. Seed katalog içeriğini değiştirmez; yalnızca sözleşmede tanımlı deterministik üretim kurallarıyla uygunluk, dağılım, potansiyel, rezerv ve başlangıç stoklarını etkiler.

Bu katalog, işlenmiş materyal veya ürün kataloğu değildir. Cevherden külçe/çelik, kütükten kereste, liften kumaş, doğal girdilerden alet/silah/mobilya/yapı bileşeni üretimi; reçeteler, tesisler, iş gücü ve üretim muhasebesi GY-08 kapsamı dışındadır ve ayrı ileri üretim aşamasında ele alınmalıdır.

**Katalogda tanımlı olmak, GY-08 ilk uygulamasında simüle edilmek veya her seed'de bulunmak anlamına gelmez.** Etkinleştirme, kaynak sağlayıcısı, generation kuralları, stok/ledger davranışı ve kabul testleri mevcut olduğunda yapılır. Sağlayıcısı olmayan bir tür için sahte rezerv/stok üretilemez.

## 2. Katalog kuralları

- `ResourceTypeId` değerleri kararlı, benzersiz ve seed-independent'tır.
- ID'ler bu belgede canonical uppercase ASCII biçiminde gösterilir; uygulamada mevcut StrongId ve naming convention'a uyarlanabilir, semantik/kimlik eşlemesi değiştirilemez.
- Katalog sıralaması ID'nin ordinal ASCII sıralamasıdır; serialization sırası unordered-container iterasyonuna bağlı değildir.
- Her tür tam olarak bir ana kategoriye ve bir erişilebilirlik sınıfına atanır.
- `renewability` türün doğal stok davranışını belirtir; çıkarım sonrası yeniden oluşumun simülasyon ayrıntıları sağlayıcı/rule sürümüne aittir.
- `provider_status` mimari hazırlık durumudur, runtime stok göstergesi değildir.
- Evrensel kataloğun sürüm/hash değişimi açık değişikliktir. ID silme, yeniden kullanma veya anlamını değiştirme geriye dönük uyumluluk kararı olmadan yapılmaz.
- Core/essential ve progression dünya ölçeği erişilebilirlik garantileri üst sözleşmedeki world-profile/test-fixture kurallarıyla doğrulanır. Rare/strategic türler için dünya çapında bulunabilirlik garantisi yoktur.

## 3. Alanların anlamı

| Alan | Değerler / açıklama |
|---|---|
| Category | `biological`, `water`, `construction_mineral`, `metal_ore`, `energy_chemical`, `gemstone` |
| Access class | `core_essential`, `progression`, `rare_strategic` |
| Renewability | `renewable`, `cyclic_environmental`, `non_renewable`, `slow_forming_nonrenewable_for_v1` |
| Provider status | `candidate_v1`: katalog tanımı; etkin runtime sağlayıcısı/acceptance kanıtı bu belgeyle iddia edilmez |
| Biological authority | GY-07 EcologyState; GY-08 ikinci authoritative biyokütle stoku tutamaz |
| Geological authority | GY-05 ayrıntılı lithology/geology sağlaymaz; maden dağılımı GY-08'in sürümlü, deterministik soyut potansiyel modelidir; gerçekçi jeoloji iddiası değildir |

## 4. Evrensel kaynak türleri

### 4.1 Biyolojik kaynaklar — 14

| ResourceTypeId | Görünen ad | Erişim sınıfı | Yenilenebilirlik | Bağımlılık / not |
|---|---|---|---|---|
| BIO_WOOD | Odun biyokütlesi | core_essential | renewable | GY-07 bitki/odunsu biyokütle; ayrı GY-08 biyokütle otoritesi yok |
| BIO_PLANT_BIOMASS | Genel bitkisel biyokütle | core_essential | renewable | GY-07 authoritative ekolojik durum |
| BIO_REEDS | Kamış/saz biyokütlesi | progression | renewable | Habitat/tür sağlayıcısı gerekli |
| BIO_FIBER | Lif sağlayan bitkisel hammadde | progression | renewable | GY-07'de uygun yield trait/provider gerekli |
| BIO_RESIN | Reçine sağlayan bitkisel hammadde | progression | renewable | GY-07'de uygun yield trait/provider gerekli |
| BIO_WILD_FRUIT | Yabani meyve | core_essential | renewable | GY-07'de uygun edible/yield trait/provider gerekli |
| BIO_EDIBLE_PLANTS | Yenilebilir yabani bitkiler | core_essential | renewable | GY-07'de uygun edible/yield trait/provider gerekli |
| BIO_FUNGI | Mantar biyokütlesi | progression | renewable | Mevcut GY-07 tür/habitat modeliyle desteklenmeli; yoksa etkin değil |
| BIO_ANIMAL_BIOMASS | Hayvansal biyokütle | progression | renewable | GY-07 hayvan durumu; bağımsız stok tutulmaz |
| BIO_HIDE | Ham deri | progression | renewable | Uygun hayvan/yield provider gerekli |
| BIO_BONE | Kemik | progression | renewable | Uygun hayvan/yield provider gerekli |
| BIO_ANIMAL_FAT | Hayvansal yağ | progression | renewable | Uygun hayvan/yield provider gerekli |
| BIO_WOOL | Yün | progression | renewable | Uygun tür ve hasat/yield provider gerekli |
| BIO_MARINE_BIOMASS | Deniz biyokütlesi | progression | renewable | GY-07 marine organism/provider bulunmadan etkinleştirilmez |

### 4.2 Su kaynakları — 2

| ResourceTypeId | Görünen ad | Erişim sınıfı | Yenilenebilirlik | Bağımlılık / not |
|---|---|---|---|---|
| WATER_FRESH | Tatlı su | core_essential | cyclic_environmental | Makro hidroğrafi/havza girdileri; tam hidrodinamik simülasyon iddiası yok |
| WATER_SALT | Tuzlu su | progression | cyclic_environmental | Deniz alanı/sea mask; tatlı suyla eşdeğer değildir |

### 4.3 İnşaat ve mineral kaynakları — 10

| ResourceTypeId | Görünen ad | Erişim sınıfı | Yenilenebilirlik | Bağımlılık / not |
|---|---|---|---|---|
| MIN_STONE | Genel taş | core_essential | non_renewable | Soyut mineral potansiyel |
| MIN_SAND | Kum | core_essential | non_renewable | Coğrafi uygunluk kuralı |
| MIN_GRAVEL | Çakıl | core_essential | non_renewable | Coğrafi uygunluk kuralı |
| MIN_CLAY | Kil | core_essential | non_renewable | Havza/terrain tabanlı soyut uygunluk |
| MIN_LIMESTONE | Kireç taşı | progression | non_renewable | Soyut mineral potansiyel |
| MIN_GYPSUM | Alçı taşı | progression | non_renewable | Soyut mineral potansiyel |
| MIN_MARBLE | Mermer | progression | non_renewable | Soyut mineral potansiyel |
| MIN_GRANITE | Granit | progression | non_renewable | Soyut mineral potansiyel |
| MIN_BASALT | Bazalt | progression | non_renewable | Soyut mineral potansiyel |
| MIN_OBSIDIAN | Obsidyen | rare_strategic | non_renewable | Dağılım garantisi yok; soyut potansiyel |

### 4.4 Metalik cevherler — 12

| ResourceTypeId | Görünen ad | Erişim sınıfı | Yenilenebilirlik | Bağımlılık / not |
|---|---|---|---|---|
| ORE_IRON | Demir cevheri | progression | non_renewable | Core progression kaynak erişilebilirlik invariantı |
| ORE_COPPER | Bakır cevheri | progression | non_renewable | Core progression kaynak erişilebilirlik invariantı |
| ORE_TIN | Kalay cevheri | progression | non_renewable | Core progression kaynak erişilebilirlik invariantı |
| ORE_LEAD | Kurşun cevheri | progression | non_renewable | Soyut yatak potansiyeli |
| ORE_ZINC | Çinko cevheri | progression | non_renewable | Soyut yatak potansiyeli |
| ORE_BAUXITE | Boksit | progression | non_renewable | Soyut yatak potansiyeli |
| ORE_SILVER | Gümüş cevheri | rare_strategic | non_renewable | Dünya çapında garanti yok |
| ORE_GOLD | Altın cevheri | rare_strategic | non_renewable | Dünya çapında garanti yok |
| ORE_NICKEL | Nikel cevheri | progression | non_renewable | Soyut yatak potansiyeli |
| ORE_COBALT | Kobalt cevheri | progression | non_renewable | Soyut yatak potansiyeli |
| ORE_CHROMIUM | Krom cevheri | progression | non_renewable | Soyut yatak potansiyeli |
| ORE_MANGANESE | Manganez cevheri | progression | non_renewable | Soyut yatak potansiyeli |

### 4.5 Enerji ve kimyasal hammaddeler — 6

| ResourceTypeId | Görünen ad | Erişim sınıfı | Yenilenebilirlik | Bağımlılık / not |
|---|---|---|---|---|
| ENR_COAL | Kömür | progression | non_renewable | Soyut yatak potansiyeli |
| ENR_PEAT | Turba | progression | slow_forming_nonrenewable_for_v1 | Yavaş oluşum; v1 stok davranışı yenilenmez kabul |
| ENR_OIL | Ham petrol | rare_strategic | non_renewable | Soyut yatak potansiyeli |
| ENR_NATURAL_GAS | Doğal gaz | rare_strategic | non_renewable | Soyut yatak potansiyeli |
| CHEM_SALT | Doğal tuz | progression | non_renewable | Doğal birikim/rezerv; üretim veya rafinasyon yok |
| CHEM_SULFUR | Kükürt | rare_strategic | non_renewable | Soyut yatak potansiyeli |

### 4.6 Değerli taşlar — 4

| ResourceTypeId | Görünen ad | Erişim sınıfı | Yenilenebilirlik | Bağımlılık / not |
|---|---|---|---|---|
| GEM_DIAMOND | Elmas | rare_strategic | non_renewable | Dünya çapında garanti yok |
| GEM_EMERALD | Zümrüt | rare_strategic | non_renewable | Dünya çapında garanti yok |
| GEM_RUBY | Yakut | rare_strategic | non_renewable | Dünya çapında garanti yok |
| GEM_SAPPHIRE | Safir | rare_strategic | non_renewable | Dünya çapında garanti yok |

## 5. Toplam ve kapsam kontrolü

| Kategori | Tür sayısı |
|---|---:|
| Biological | 14 |
| Water | 2 |
| Construction/mineral | 10 |
| Metallic ores | 12 |
| Energy/chemical | 6 |
| Gemstones | 4 |
| **Toplam** | **48** |

Bu sayım katalog adaylarının sayısıdır; ilk uygulamada etkinleştirilmiş/kanıtlanmış runtime kaynak türü sayısı değildir.

## 6. Biyom ve coğrafya uyumluluğu

GY-06'nın 12 biyomu ve GY-05'in mevcut coğrafi girdileri kaynak uygunluğu için girdi olarak kullanılır; biyom enum'ları kaynak türüne dönüştürülmez. Kaynak türüne ait kesin biome/elevation/sea/land/habitat maskeleri, provider ve generation rule sürümüyle tanımlanmalı, test fixture'larıyla doğrulanmalıdır.

GY-05 ayrıntılı litoloji, fay, kayaç tabakası veya gerçek maden jeolojisi sunmadığından metal/mineral yatakları ilk sürümde yalnızca deterministik soyut oyun potansiyeliyle modellenebilir. Bu sınırlama belge ve UI/diagnostic anlatımında korunmalıdır.

GY-07 mevcut katalogda türleri prosedürel üretir ancak her kaynak verimini (lif, reçine, meyve, deri vb.) sağlayan authoritative harvest/yield arayüzü sunmaz. GY-08'deki salt-okunur biyokütle aggregate projection'ı yalnızca ekolojik durumun görünümüdür; hasat, verim veya çıkarım sağlayıcısı değildir. Bu nedenle 14 biyolojik katalog türü, ilgili GY-07 yield traits/provider ve GY-08 generation/ledger entegrasyonu ile testleri sağlanana kadar bilinçli olarak etkinleştirilmez; bunlar 34 etkin provider sayısına dahil değildir.

## 7. Etkinleştirme kapısı

Bir kaynak türü runtime'da etkin kabul edilmeden önce aşağıdakiler gerekir:

1. Kararlı ResourceTypeId ve catalog schema/version kaydı.
2. Açık unit ve fixed-width quantity/capacity tanımı.
3. Coğrafya/biome/habitat uygunluk kuralları ve provider sürümü.
4. Seed-independent catalog fixture ve determinism hash testi.
5. Seed-dependent distribution/stock generation testi.
6. Renewable/non-renewable günlük ledger invariant testleri.
7. Core/progression ise world-profile seviyesinde erişilebilirlik testi; rare ise garanti yokluğu politikasının testi.
8. Biyolojik türse GY-07 authoritative harvest/yield entegrasyon testi.
9. Benchmark/bellek bütçesi ve canonical serialization doğrulaması.

## 8. Kapsam dışı ürün örnekleri

Aşağıdakiler ResourceTypeId değildir ve bu katalogda tanımlanmaz: kereste, tahta, demir külçesi, çelik, kumaş, kâğıt, cam, tuğla, alet, silah, zırh, mobilya ve yapı bileşenleri. Bunlar ayrı ileri üretim aşamasında ProductCatalog/MaterialCatalog, recipe, process ve product stock modelleriyle ele alınır.

## 9. Değişiklik politikası

Katalog genişletme veya kaynak anlamını değiştirme, bu dosyanın sürümünü ve canonical catalog hash'ini güncellemeyi gerektirir. Mevcut ID'ler başka kaynak anlamına yeniden atanamaz. Katalogdaki bir türü runtime'da devre dışı bırakmak, evrensel tanımdan silmek anlamına gelmez; provider/activation configuration üzerinden açıkça yapılır. Her değişiklik GY-08 sözleşmesinin kabul testleriyle birlikte gözden geçirilir.
