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

## Açık / kanıt bekleyen
- GY-07 authoritative harvest mutation bridge.
- Mevsime göre catalog-owned regeneration/loss rules; callback şimdilik günlük delta girdisi sağlıyor.
- Save/load participant.
- Small/Medium/Large benchmark ve 4 GiB pipeline RSS bütçesi.
- Ubuntu/Windows dört CI job, golden hash fixtures, sequential/time-skip parity.
