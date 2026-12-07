# GY-08 — Kaynaklar ve Doğal Döngüler Kabul Kaydı
- Branch: `feature/kaynaklar-ve-dogal-donguler`
- Bağlayıcı referans: `docs/foundation` GY-08 contract + universal catalog v1.0
- Durum: **Uygulama sürüyor; kabul edilmedi.**

## İlk uygulama dilimi
- 48 sabit ResourceTypeId; canonical ID sıralaması ve versioned FNV-1a katalog fingerprint.
- 34 non-biological provider etkin; 14 biyolojik tür GY-07 harvest/yield provider bulunmadığı için stok üretiminden kapalı.
- MacroGeography/ClimateBiomes world/seed/grid uyumu.
- Domain-separated RNG, sparse stock field, capacity invariants, content/metadata fingerprints.
- Aktif core/progression türleri için world-artifact seviyesinde en az bir stok garantisi.
- Transactional günlük ledger; regeneration, capacity overflow, actual/unfulfilled extraction, natural loss.
- Canonical little-endian serialization/deserialization and chunked SaveGame SnapshotParticipant manifest+payload bridge (16 MiB chunks, bounded count).
- SimulationPipeline world-state-transition phase daily-boundary callback; atlanan gün fail-fast.
- GenerationContext typed artifact output.
- EcologyState bitkisel biyokütlesi için salt-okunur, örnek hücre bazlı aggregate projection; ikinci stok otoritesi veya bağımsız persistence oluşturmaz.

## Kayıt/yükleme entegrasyonu
- `WorldSession → SaveGame → SnapshotParticipantRegistry → restore` akışını kapsayan `WorldSession save/load preserves natural resource continuation` testi eklendi.
- Test; kaynak dünyasının canonical/metadata/snapshot hash değerlerini, ledger zincir hash ve sıra değerlerini, son işlenen günü ve stokları kayıt/yükleme sonrasında karşılaştırır.
- İlgili commitler: `567331ba669fad27a6249f7b436afa17432d41bd`, `52d4e5914b0cbf83a051ca20e666a403e2280dd4`.
- GitHub Actions C++ CI run #571 (`47857988309`) bu commit için başlatıldı; son kontrol anında tüm alt işler `queued`. Bu nedenle entegrasyon testi henüz CI tarafından doğrulanmış sayılmaz.

## Açık / kanıt bekleyen
- GY-07 authoritative harvest mutation bridge; biyolojik kaynak sağlayıcıları kapalı kalır.
- Katalogdaki renewal/loss rule ID ve sürümlerini günlük/seasonal uygunluk, stok açığı ve mevcut durumdan gerçek delta üreten catalog-owned kurallara bağlamak. Mevcut callback günlük delta girdisi sağlar; tek başına üretim çevresel kural sağlayıcısı değildir.
- Gerçek oyun runtime composition noktasında kaynak günlük sistemi ve SnapshotParticipant kayıtlarının otomatik bağlanması.
- Small/Medium/Large benchmark sonuçlarının, 4 GiB pipeline RSS bütçesinin ve sequential/time-skip parity kanıtının CI çıktılarıyla doğrulanması.
- Ubuntu/Windows Debug/Release CI, formatting/static analysis ve golden hash fixture sonuçlarının başarılı olduğunun doğrulanması.

## Kabul sınırı
- CI tamamlanmadan yeni kayıt/yükleme testi başarılı kabul edilmez.
- Onaylı sözleşmede sayısal çevresel katsayı bulunmadığından yağış, buharlaşma, yenilenme veya doğal kayıp oranları tahmin edilerek eklenemez.
- Ürün/işleme zinciri bu aşamanın kapsamı dışındadır; GY-08 yalnızca doğal kaynak stokları ve doğal döngü altyapısını sağlar.
