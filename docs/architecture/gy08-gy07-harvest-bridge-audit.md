# GY-08 / GY-07 — Hasat Köprüsü Teknik Denetimi

- İncelenen dal: `feature/kaynaklar-ve-dogal-donguler`
- Denetim kapsamı: GY-07 ekoloji durum modeli, tür kataloğu, günlük simülasyon ve GY-08 kaynak kataloğu/ledger.
- Sonuç: Biyolojik kaynak sağlayıcısı henüz güvenli biçimde etkinleştirilemez. Bu bir uygulama tercihi değil, mevcut veri sözleşmelerindeki eksiklerin sonucudur.

## Doğrulanmış mevcut sözleşmeler

1. `EcologyState::plants` içindeki `PlantCommunity::biomass` bir `uint32_t` değeridir. `PlantSpecies::biomass_capacity` aynı tür için üst sınırı tanımlar. Bu değerler ekoloji simülasyonunda büyüme, otçul tüketimi ve yayılma tarafından kullanılır.
2. `PlantSpecies::forage_value_ppm` 0–1.000.000 aralığında normalize edilmiş bir ekolojik özellik olarak doğrulanır. Mevcut günlük simülasyon bu alanı hasat verimine veya kaynak stok miktarına dönüştürmez.
3. `AnimalPopulation::count` birey sayısıdır; hayvansal biyokütle, yağ, kemik, deri veya yün için kütle/yield sözleşmesi değildir.
4. `advance_ecology_day` önce `EcologyState next = state` kopyası üzerinde işlem yapar, bütün günlük ekolojik değişimleri uygular, son durumu doğrular ve en sonda `state` üzerine taşır. Günlük işlem mevcut haliyle atomiktir; ancak dışarıdan hasat işlemi sunmaz.
5. GY-08 katalog tanımında biyolojik kaynakların stok birimi `biomass-unit`, sağlayıcı durumu ise `blocked_missing_ecology_harvest_provider` olarak belirlenmiştir. GY-08 günlük ledger ayrı bir stok miktarı tutar ve kendi başına ekoloji biyokütlesini değiştirmez.

## Neden doğrudan bağlamak doğru değil?

- Bir bitki türünün mevcut biyokütlesini doğrudan `BIO_WOOD`, `BIO_FIBER`, `BIO_EDIBLE_PLANTS` gibi birden fazla kaynak stokuna kopyalamak aynı fiziksel biyokütleyi birden fazla kez sayar.
- `forage_value_ppm` hasat verimi değildir; bu alanı kaynak birimi dönüşümü olarak kullanmak mevcut GY-07 sözleşmesinde tanımlı olmayan bir anlam yükler.
- Hayvan popülasyon sayısını kütleye çevirecek tür başına canlı ağırlık, kesim verimi ve yan ürün oranları bulunmamaktadır.
- GY-08 ledger'ını ekoloji state'inden bağımsız güncellemek, hasat edilen miktarın ekoloji tarafında hâlâ mevcut görünmesine yol açar.

## Biyolojik sağlayıcıyı açmadan önce gerekli sözleşme

1. **Tür-kaynak yield kataloğu:** Tür kimliği, üretilmesine izin verilen kaynak türü, kaynak başına yield oranı, ölçü birimi ve şema/sürüm bilgisi. Her fiziksel biyokütle havuzu için kaynakların toplam tahsisi 1.0'ı aşmamalıdır.
2. **Açık biyokütle birimi:** Bitki biyokütlesi için sabit bir temel birim tanımlanmalı; GY-08 `biomass-unit` ile bire bir uyumu veya dönüşüm katsayısı açıkça belirtilmelidir.
3. **Hayvansal verim:** Hayvan türleri için birey başına canlı biyokütle ve ürün verimleri ayrıca tanımlanmalıdır. Bu veri gelmeden hayvansal biyolojik kaynaklar kapalı kalmalıdır.
4. **Atomik ortak işlem:** Hasat talebi önce ekoloji ve kaynak tarafında doğrulanmalı; iki sistem için staged kopyalar hazırlanmalı; stok ve ekoloji değişiklikleri ancak ikisi de doğrulanırsa birlikte commit edilmelidir. Hata halinde iki state de değişmeden kalmalıdır.
5. **Tek sahiplik:** GY-08 kaynak stoğu, ekoloji biyokütlesinin ikinci bir kopyası olmamalıdır. Biyolojik kaynak miktarı ekolojideki fiziksel havuzun türetilmiş/hasat edilebilir payı olarak ele alınmalı; stok ledger yalnızca hasat edilmiş veya ayrılmış miktarı temsil etmelidir.
6. **Test kanıtı:** Kaynak başına yield muhasebesi, çift sayım engeli, yetersiz biyokütle, kapasite sınırı, geçersiz tür/kaynak eşleşmesi, overflow ve başarısız işlemde iki state'in hash/eşitlik bakımından değişmemesi test edilmelidir.

## Bu denetimden çıkan uygulama kararı

- 14 biyolojik kaynak türü mevcut katalogda kapalı kalır.
- Bu aşamada biyokütleyi kaynak stoğuna kopyalayan veya tahmini oranlarla dönüştüren bir adapter eklenmez.
- Önce tür-kaynak yield kataloğu ve temel biyokütle birimi GY-08 sözleşmesine eklenir; ardından atomik hasat işlemi uygulanır.
- GY-08'in biyolojik olmayan 34 sağlayıcısı bu karardan etkilenmez.

Bu belge bir kabul/onay kaydı değildir; GY-08'in açık kalan GY-07 entegrasyon engelini kod kanıtlarına dayanarak tanımlar.
