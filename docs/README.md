# Eldoria C++ — Belgeler

Bu dizin, Eldoria C++ projesinin mimari sözleşmelerini, karar kayıtlarını, teknik standartlarını ve aşama yol haritasını içerir. Tamamlanmış aşamalar güncel çalışma talimatı değil, doğrulanmış tarihsel kayıt olarak okunmalıdır.

## Başlangıç ve genel mimari

- [Eldoria mimarisi — tarihsel başlangıç taslağı](architecture/eldoria-architecture.md)
- [Core Foundation](architecture/core-foundation.md)
- [Teknik standartlar](standards/technical-standards.md)
- [Geliştirme yol haritası](roadmap/development-roadmap.md)

## Kanonik teknik kayıtlar

| Alan | Kanonik belge | Durum |
|---|---|---|
| Dünya zamanı, takvim, scheduler, time-skip, aksiyon zamanı ve zaman çekirdeği save/load sözleşmeleri | [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma](architecture/world-time-core-complete.md) | Aşama 1–8 tamamlandı |
| Bölgesel kimlikler, dünya grid'i, chunk adresleme ve sınırlar | [Bölgesel Dünya Koordinatları ve Adresleme](architecture/regional-world-addressing.md) | Aşama 3 tamamlandı |
| Seed/stream türetimi, Generation Configuration, stage/context/artifact ve deterministik DAG | [Prosedürel Üretim Çekirdeği — Uygulama Kaydı](architecture/procedural-generation-core-implementation.md) | Aşama 4 tamamlandı |
| Aşama 4 tasarım kapsamı ve kabul şartları | [Prosedürel Üretim Çekirdeği — Plan](architecture/procedural-generation-core-plan.md) | Uygulama kaydıyla birlikte okunmalı; plan uygulama durumunun kanıtı değildir |
| Makro coğrafya üretim algoritmaları | [Makro Coğrafya Üretimi](architecture/macro-geography-generation.md) | Aşama 5 tamamlandı |
| Makro coğrafya kabul kanıtları | [Aşama 5 Kabul Kaydı](architecture/stage-5-macro-geography-acceptance.md) | Kabul/test kanıtları |
| Makro coğrafya kapanış, ölçüm ve devir | [Aşama 5 Kapanış Raporu](architecture/stage-5-macro-geography-closure-report.md) | Kapanış kaydı |
| İklim, mevsimsel sıcaklık/yağış, RNG ve 12 biyom üretim sözleşmesi | [GY-06 Mimari Planı](architecture/stage-6-climate-biomes-plan.md) | Aşama 6 tamamlandı; teknik referans |
| GY-06 uygulama adımları ve kapanış iş akışı | [GY-06 Uygulama Talimatları](architecture/stage-6-climate-biomes-implementation-guide.md) | Tarihsel uygulama referansı; aşama kapalı |
| GY-06 test, CI, hash ve benchmark kanıtları | [GY-06 Kabul Kaydı](architecture/stage-6-climate-biomes-acceptance.md) | Kabul ve doğrulama kanıtı |
| Ekoloji tür kataloğu, habitat, bitki toplulukları, hayvan popülasyonları, zaman, performans ve kabul sözleşmesi | [GY-07 Ekoloji ve Canlı Sistemleri — Detaylı Teknik Sözleşme](architecture/stage-7-ecology-living-systems-contract.md) | Mimari sözleşme onaylandı; uygulama bekliyor |
| Bölgesel dünya adresleme kararı | [ADR-0007](decisions/ADR-0007-world-grid-addressing.md) | Bağlayıcı karar |
| Makro coğrafya sözleşmeleri | [ADR-0008](decisions/ADR-0008-macro-geography-contracts.md) | Bağlayıcı karar |
| İklim ve biyom üretim sözleşmesi | [ADR-0009](decisions/ADR-0009-climate-biome-generation.md) | Bağlayıcı karar |

## Mimari karar kayıtları (ADR)

- [ADR-0001: Bölgesel Dünya Modeli](decisions/ADR-0001-regional-world-model.md)
- [ADR-0002: Hibrit Dünya Simülasyonu](decisions/ADR-0002-hybrid-world-simulation.md)
- [ADR-0003: Görsel Altyapının Paralel Geliştirilmesi](decisions/ADR-0003-parallel-rendering.md)
- [ADR-0004: Dünya Oturumu Modları](decisions/ADR-0004-world-session-modes.md)
- [ADR-0005: Dünya Zamanı ve Aksiyon Süreleri](decisions/ADR-0005-world-time-and-action-time.md)
- [ADR-0006: Aşama Yönetişimi ve Çekirdek Değişmezleri](decisions/ADR-0006-development-stage-governance-and-core-invariants.md)
- [ADR-0007: Dünya Grid Adresleme](decisions/ADR-0007-world-grid-addressing.md)
- [ADR-0008: Makro Coğrafya Sözleşmeleri](decisions/ADR-0008-macro-geography-contracts.md)
- [ADR-0009: İklim ve Biyom Üretim Sözleşmesi](decisions/ADR-0009-climate-biome-generation.md)

## Dünya kurgu/lore

- [Eldoria Dilinin Uzun Vadeli Tasarımı](worldbuilding/eldoria-language-long-term-design.md)

## Belge düzeni ilkesi

- Her sistem için güncel teknik sözleşme tek bir kanonik belgede tutulur.
- Planlar kapsam ve niyet kaydıdır; tamamlanma durumu uygulama/kabul raporları ve CI kanıtlarıyla belirlenir.
- ADR'ler tarihsel ve bağlayıcı kararları korur; teknik uygulama ayrıntılarının kopyası hâline getirilmez.
- Tamamlanmış aşamaların eski, yalnızca yönlendirme yapan kısa dosyaları tutulmaz. Git geçmişi commit kayıtlarında korunur.
