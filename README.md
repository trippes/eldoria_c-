# Eldoria C++

Eldoria, C++20 ile geliştirilen; prosedürel olarak oluşturulan, uzun süreli dünya simülasyonunu merkeze alan bir oyun projesidir. Öncelik, oyuncudan bağımsız biçimde tutarlı bir dünya altyapısı kurmak; görsel katmanı bu simülasyonun üzerinde ve onunla paralel geliştirmektir.

Bu depo, Eldoria C++ projesinin kaynak kodunu ve teknik belgelerini barındırır. **Eldoria Engine ayrı bir projedir; bu depoyla karıştırılmamalıdır.**

## Projeye hızlı başlangıç

Projeyi tanımak ve geliştirme çalışmalarını doğru sırayla takip etmek için şu iki belgeyle başlayın:

1. **[Belge rehberi](docs/README.md)** — Mimari belgelerin, teknik sözleşmelerin, ADR kararlarının ve tarihsel tamamlanma kayıtlarının nerede bulunduğunu açıklar.
2. **[Geliştirme yol haritası](docs/roadmap/development-roadmap.md)** — GY aşamalarını, tamamlanma durumlarını, kapsamları ve kabul ölçütlerini gösterir.

İlk teknik okumalar için:
- [Genel mimari](docs/architecture/eldoria-architecture.md)
- [Teknik standartlar](docs/standards/technical-standards.md)
- [Core Foundation](docs/architecture/core-foundation.md)

## Güncel geliştirme durumu

**Tamamlanan genel yol haritası aşamaları:** GY-01 Proje İskeleti ve Geliştirme Altyapısı, GY-02 Core Temeli, GY-02B Dünya Zamanı ve Takvim Temeli, GY-03 Bölgesel Dünya Koordinatları ve Adresleme, GY-04 Prosedürel Üretim Çekirdeği, GY-05 Kıtalar ve Büyük Ölçekli Coğrafya, GY-06 İklim ve Biyomlar ve GY-07 Ekoloji ve Canlı Sistemleri.

**GY-08 durumu:** Kaynaklar ve Doğal Döngüler uygulama çalışması 2026-12-07 tarihinde kullanıcı kararıyla mevcut kapsamı bakımından şimdilik kapatıldı. Bu idari kapanış resmî teknik kabul anlamına gelmez; clang-format, clang-tidy ve benchmark/4 GiB bellek kanıtı gibi açık kalite kapıları GY-09 toplu değerlendirmesine devredildi.

**Sıradaki planlı aşama:** GY-09 — Hibrit Simülasyon Altyapısı.

Aşamaların güncel ve bağlayıcı durumu için bu özet yerine daima [geliştirme yol haritasını](docs/roadmap/development-roadmap.md) ve ilgili kabul/kapanış kayıtlarını esas alın. Tamamlanmış aşamaların plan ve kabul maddeleri tarihsel kayıt niteliğindedir; bekleyen işler olarak yorumlanmamalıdır. GY-08'in açık teknik kalite kapıları ise GY-09 toplu değerlendirmesine devredilmiş kayıtlı takip maddeleridir.

## Proje yaklaşımı

- Dünya simülasyonu, oyuncu ve görsel katmandan önce tasarlanır.
- Dünya üretimi deterministik, sürümlenebilir ve test edilebilir sözleşmelere dayanır.
- Büyük dünya ölçeği; bölgesel adresleme, kontrollü üretim aşamaları ve ileride hibrit simülasyon yaklaşımıyla ele alınır.
- Yeni sistemler mevcut Core, dünya zamanı ve prosedürel üretim sözleşmelerini gerekçesiz biçimde çoğaltmamalı veya atlamamalıdır.
- Her geliştirme aşaması, kendi kapsamı, bağımlılıkları, test planı ve ölçülebilir kabul koşullarıyla yürütülür.

## Aşama adlandırması

Belgelerde iki farklı aşama dizisi kullanılır:

- **GY-XX:** Genel geliştirme yol haritası aşamaları. Örneğin GY-05, Kıtalar ve Büyük Ölçekli Coğrafya aşamasıdır.
- **ZÇ-XX:** Dünya Zamanı Çekirdeği'nin tarihsel uygulama aşamaları. ZÇ-01–ZÇ-08 tamamlanmıştır.

Bu numaralandırmalar birbirinden bağımsızdır. Örneğin GY-05 ile ZÇ-05 aynı çalışmayı ifade etmez. Ayrıntılar için [ADR-0006 — Aşama Yönetişimi ve Çekirdek Değişmezleri](docs/decisions/ADR-0006-development-stage-governance-and-core-invariants.md) belgesine bakın.

## Belge yapısı

| Dizin | İçerik |
|---|---|
| `docs/architecture/` | Mimari tasarım, sistem sözleşmeleri ve uygulama kayıtları |
| `docs/decisions/` | Mimari karar kayıtları (ADR) |
| `docs/roadmap/` | Genel geliştirme yol haritası |
| `docs/standards/` | Kodlama ve teknik geliştirme standartları |
| `docs/worldbuilding/` | Dünya kurgusu ve dil tasarımı |

Belge türlerinin nasıl kullanılacağı ve hangi kaydın kanonik olduğu [belge rehberinde](docs/README.md) açıklanır.

## Katkı ve geliştirme disiplini

Bir değişikliğe başlamadan önce ilgili mimari sözleşmeleri ve ADR kayıtlarını okuyun. Ardından yol haritasındaki mevcut aşamanın kapsamını, bağımlılıklarını ve kabul koşullarını doğrulayın. Tamamlanma iddiası yalnızca kodun derlenmesine değil, ilgili otomatik testlere ve tanımlı doğrulama kanıtlarına dayanmalıdır.

Yeni bir karar mevcut mimari sözleşmeyi etkiliyorsa, değişikliği yalnızca kodda bırakmayın; ilgili belge ve gerekiyorsa ADR kaydını da güncelleyin.

---

**Önemli bağlantılar:** [Belge rehberi](docs/README.md) · [Geliştirme yol haritası](docs/roadmap/development-roadmap.md) · [Genel mimari](docs/architecture/eldoria-architecture.md)
