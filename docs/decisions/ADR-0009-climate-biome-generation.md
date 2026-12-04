# ADR-0009: GY-06 İklim ve Biyom Üretim Sözleşmesi

- Durum: Kabul edildi — mimari kararlar uygulanmış ve doğrulanmıştır
- Tarih: 2026-12-03
- Kapsam: GY-06 — İklim ve Biyomlar
- Ön koşul: ADR-0008 Makro Coğrafya sözleşmeleri
- Uygulama durumu: Uygulandı ve kabul edildi (2026-12-04)

## Bağlam

GY-05, fiziksel birim ölçeği tanımlamayan, deterministik ve sürümlü bir makro örnek kafesi üretir. Her örnekte kara/deniz, soyut yükselti, dağ kuşağı ve drenaj/havza bilgisi bulunur. GY-06'nın bu girdilerden iklim ve biyom üretmesi gerekirken GY-05'in örnekleme, hash, RNG ve GenerationGraph sözleşmelerini değiştirmemesi gerekir.

## Kararlar

### 1. İklim matematiği ve RNG

- İklim formülleri deterministik tamsayı/sabit nokta matematiğiyle hesaplanır.
- Sıcaklık ve yağış varyasyonu için bağımsız domain stream'leri kullanılır: `stage6.climate.temperature.v1` ve `stage6.climate.precipitation.v1`.
- Domain stream'lerinin RNG tüketimi ve örnek/mevsim sırası sabittir ve algoritma sürümüne dahildir.
- Biyom sınıflandırması RNG kullanmayan saf deterministik dönüşümdür.
- Kayan nokta canonical artifact'e girmez; ara hesaplarda da platform farklılığı oluşturabilecek floating-point davranışından kaçınılır.

### 2. Mevsimsel alanlar

- İlk sürüm ilkbahar, yaz, sonbahar ve kış için ayrı sıcaklık ve yağış alanları üretir.
- Generation kendi `ClimateSeason` türünü tanımlar; Simulation `WorldSeason` veya `WorldCalendar` türlerini içe almaz.
- Takvim eşlemesi daha sonra Simulation tarafında adaptör olarak yapılır.

### 3. Yağış ve orografi

- Yağış deniz nem kaynağı, denize uzaklık, yükselti, mevsimsel hâkim rüzgâr ve yağmur gölgesiyle hesaplanır.
- Rüzgâr yönleri mevsim bazında açık konfigürasyondur.
- Denizden uzaklık ve nem taşınımı makro örnek kafesi üzerinde deterministik komşuluk/örnek sırasıyla hesaplanır.
- Dağ bariyeri ve leeward nem kaybı sabit noktalı, sürümlü kurallarla tanımlanır.
- Fiziksel mesafe veya yükselti birimi varsayılmaz; bu değerler GY-05'in soyut makro birimleri ve normalize kafes koordinatlarıdır.

### 4. Biyom kataloğu

İlk sürüm 12 kara biyomu içerir:

1. Tropical rainforest
2. Tropical seasonal forest
3. Savanna
4. Hot desert
5. Cold desert
6. Temperate grassland/steppe
7. Temperate deciduous forest
8. Temperate coniferous forest
9. Mediterranean woodland/shrubland
10. Boreal forest/taiga
11. Tundra
12. Alpine

Deniz örnekleri kara biyomu almaz. Sulak alan, mangrov, buz örtüsü ve mikrohabitatlar ilk katalog dışındadır. Kapalı havza tek başına sulak alan kanıtı kabul edilmez.

### 5. Bağımlılık ve artifact

- GY-06, GY-05 `MacroGeography` çıktısını typed GenerationContext output üzerinden tüketir.
- Mevcut GenerationGraph ve GenerationContext kullanılır; ikinci graph/RNG sistemi oluşturulmaz.
- Generation katmanı `eldoria::world` dışındaki Simulation, App veya renderer katmanlarına bağımlı olmaz.
- `ClimateBiomes` artifact'i format, schema, config ve generator sürümlerini taşır; canonical içerik ve metadata hash'leri ayrıdır.
- Canonical serialization sabit genişlikli little-endian tamsayılar ve açık enum kodları kullanır.

## Sonuçlar

- Aynı girdiler, seed, config ve sürümler aynı iklim/biyom artifact'ini üretir.
- Sıcaklık ve yağış RNG tüketimleri birbirinden yalıtılır.
- Dört mevsim için veri hacmi artar; bellek bütçesi yeni benchmark ile doğrulanmalıdır.
- Fiziksel dünya ölçeği tanımlanmadan fiziksel sıcaklık/yağış birimleri iddia edilemez.
- Yeni biyomlar veya algoritma değişiklikleri katalog/algoritma sürümlemesi ve golden fixture güncellemesi gerektirir.

## Uygulama doğrulaması

Uygulama, ADR-0009 kararlarını değiştirmeden tamamlandı. GY-05 `MacroGeography` girdisi typed `GenerationContext` output üzerinden tüketilir; `ClimateBiomes` typed output olarak yayımlanır. Dört mevsim alanları, bağımsız RNG domain'leri, 12 biyom, sabit nokta aritmetiği ve canonical artifact/hash davranışı testlerle doğrulanmıştır.

Nihai CI run #444, Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release yapılandırmalarının tamamında başarılıdır; her yapılandırmada 267/267 CTest geçmiştir. [GY-06 Kabul Kaydı](../architecture/stage-6-climate-biomes-acceptance.md) benchmark, bellek, kalite kontrolü ve CI kanıtlarını içerir.

Ayrıntılı veri modeli, graph aşamaları ve mimari sözleşme [GY-06 Mimari Planı](../architecture/stage-6-climate-biomes-plan.md) içinde tanımlanır.
