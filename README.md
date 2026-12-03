# Eldoria

Eldoria, C++20 ile geliştirilen bağımsız bir yaşayan dünya rol yapma ve simülasyon oyunudur.

Bu depo, Eldoria oyununun C++ uygulamasını içerir. Oyunun dünya simülasyonuna temel oluşturan **Dünya Zamanı Çekirdeği** tamamlanmıştır. Çekirdek, her dünya oturumu için tek zaman otoritesi ve oyun sistemlerinin ortak, deterministik yürütme altyapısını sağlar.

## Mevcut geliştirme durumu

- **Dünya Zamanı Çekirdeği: Aşama 1–8 tamamlandı.**
- **Core Foundation (Aşama 2): TAMAMLANDI.** Uygulama, bağımsız Core testleri ve dört zorunlu CI yapılandırmasının doğrulaması başarılıdır.
- **Bölgesel dünya koordinatları ve adresleme (Aşama 3): TAMAMLANDI.** Coğrafi güçlü kimlikler, ebeveyn-çocuk kayıtları, sonlu dünya sınırları, grid/chunk adresleme ve komşuluk sözleşmeleri uygulandı; dört zorunlu CI yapılandırması başarılı oldu.
- Çekirdek, mevcut onaylanmış kapsamıyla kapatılmıştır; yeni bir zaman çekirdeği aşaması tanımlanmamıştır.
- Aşamaların plan, teknik tasarım, uygulama/kabul ve tarihsel doğrulama kayıtları [Birleşik Dünya Zamanı Çekirdeği Belgesi](docs/architecture/world-time-core-complete.md) içinde bir araya getirilmiştir.
- Bağlayıcı mimari değişmezler [ADR-0006](docs/decisions/ADR-0006-development-stage-governance-and-core-invariants.md), zaman ve aksiyon kararları ise [ADR-0005](docs/decisions/ADR-0005-world-time-and-action-time.md) içinde tutulur.

## Tamamlanan zaman çekirdeği

### Ortak zaman ve tick yürütme

- `WorldTick`, 64 bit monoton dünya zamanı birimidir.
- Her `WorldInstance` kendi tek otoriter `WorldClock` örneğine sahiptir.
- Dünya saati yalnızca `SimulationRuntime` tarafından, başarılı simülasyon tick'i commit edildiğinde ilerletilir.
- Simülasyon sabit 60 Hz hedefinde çalışır; bir tick oyun içi saniyenin 1/60'ını temsil eder.
- Gerçek zamandan tick üretiminde kesirli süre ve henüz işlenmemiş tam tick'ler korunur. İşleme bütçesi veya güncelleme parçalanması zaman kaybına neden olmaz.
- Pause/resume, monoton saat örnekleme başlangıcı, süreklilik durumunun geri yüklenmesi ve taşma/hata güvenliği tanımlanmış ve test edilmiştir.
- `MonotonicClock` platformdan bağımsız bir arayüzdür. Testlerde kontrollü sahte saat kullanılır; üretim platform saat adaptörü ve SDL3 entegrasyonu bu çekirdeğin tamamlanmış kapsamına dahil değildir.

### Deterministik simülasyon ve zamanlanmış olaylar

- Simülasyon adımlarının faz sırası ve commit sınırları tanımlanmıştır.
- Sistem ve olay yürütme sıralaması deterministiktir.
- Kararlı kimlik/sequence sözleşmeleri, deterministik RNG akışları ve durum karşılaştırma/tekrar oynatma doğrulamaları bulunur.
- Zamanlanmış olaylar için kayıt, sıralama, iptal, faz yürütme, snapshot ve restore altyapısı tamamlanmıştır.

### Dünya takvimi

- Sürümlü takvim tanımı veri dosyasından yüklenir ve doğrulanır.
- Takvim, `WorldTick` değerini tarih/saat alanlarına dönüştürür; `WorldClock` değerini kendisi ilerletmez.
- Eldoria takvimi 12 ay, 30 günlük adlandırılmış gün döngüsü ve dört mevsim tanımlarına sahiptir.
- `WorldDefinition` paylaşılabilir ve değişmez takvim tanımını; `WorldInstance` ise kendi epoch'unu ve saatini taşır.
- Prosedürel başlangıç tarihi, takvim sınırları, geçersiz veri ve sayısal taşma durumları için doğrulamalar ve testler bulunur.

### Olay tabanlı zaman atlaması

- Zaman atlaması, normal simülasyon tick pipeline'ını ve olay zamanlamasını kullanır.
- Atlanan zaman, olay sınırlarına göre parçalara ayrılarak yürütülür.
- Kritik olaylar işlendiği ve ilgili tick commit edildiği güvenli noktada zaman atlamasını kesebilir.
- İptal, hata ve kısmi ilerleme davranışları tanımlanmıştır.
- Zaman atlaması ile normal tick yürütmesinin sonuç eşdeğerliği testlerle denetlenir.

### Aksiyon zaman altyapısı

- Aksiyon tanımı ile çalışan aksiyon örneği birbirinden ayrılmıştır.
- Aksiyon yaşam döngüsü, ilerleme, tamamlanma, iptal, çatışma/kesinti ve deterministik yürütme sözleşmeleri tanımlanmıştır.
- Aksiyonlar kendi saatlerini oluşturmaz; ortak dünya tick ve simülasyon pipeline altyapısını kullanır.
- Zaman atlaması ve zamanlanmış olaylarla entegrasyon sağlanmıştır.
- Aksiyon devam durumunun snapshot/restore ve terminal bildirimlerinin güvenli tüketimi test edilmiştir.

### Kayıt/yükleme (Save/Load)

- Dünya zamanı, Runtime devam durumu, takvim epoch'u, zamanlanmış olaylar, aksiyonlar ve deterministik RNG akışları için kalıcılık sözleşmeleri uygulanmıştır.
- Kayıt biçimi, sürümleme, doğrulama, hata raporlama ve yükleme sırasında durumun yeniden kurulması ele alınmıştır.
- Dünya oturumu geri yüklemesi; saat, Runtime, Scheduler ve ActionSystem durumlarını birlikte kurar.
- Round-trip, devamlılık, deterministik sonuç, bozuk kayıt ve hata senaryoları test kapsamındadır.

## Doğrulama ve CI

Güncel `feature/world-time-core` dalındaki 3 Aralık 2026 tarihli Aşama 3 kod commit'i `e654c82` için zorunlu dört CI yapılandırmasının tamamı başarılıdır:

| Platform | Yapılandırma | Sonuç |
|---|---|---|
| Ubuntu Linux | Debug | Başarılı |
| Ubuntu Linux | Release | Başarılı |
| Windows (MSYS2 UCRT64) | Debug | Başarılı |
| Windows (MSYS2 UCRT64) | Release | Başarılı |

[GitHub Actions — Aşama 3 son C++ CI çalışması](https://github.com/trippes/eldoria_c-/actions/runs/47084973766)

CI, CMake yapılandırma, derleme ve CTest adımlarını kapsar. Aşamaların ayrıntılı test listeleri, tarihsel kabul kayıtları ve kapsam sınırları için [birleşik teknik belgeye](docs/architecture/world-time-core-complete.md) bakın.

## Uygulama hedefi

CMake, `eldoria_app` adlı minimal uygulama yürütülebilirini üretir. Bu hedef şu an yalnızca proje iskeletini doğrulayan başlangıç kabuğudur; oyun döngüsü, pencere sistemi veya renderer içermez.

## Kod kalite yapılandırması

- `.clang-format` ortak C++ biçimlendirme kurallarını tanımlar.
- `.clang-tidy` bugprone, performance ve portability analiz gruplarını yapılandırır.
- Bu dosyalar analiz araçlarının yapılandırmasıdır; mevcut CI iş akışı henüz clang-format/clang-tidy çalıştırmıyor.

## Gereksinimler

- C++20 uyumlu derleyici
- CMake 3.25 veya üzeri
- Ninja
- Test bağımlılığı Catch2 v3.8.1 (CMake FetchContent ile alınır)

İlk yapılandırmada Catch2, CMake FetchContent üzerinden indirilir. Bu nedenle ilk yapılandırma sırasında internet bağlantısı gerekir.

## Yapılandırma, derleme ve test

Debug:

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Release:

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release
```

## Mimari belgeler

- [Core Foundation](docs/architecture/core-foundation.md): genel türler, kimlikler, temel matematik, deterministik RNG, hata/tanı sözleşmeleri ve Core bağımlılık sınırı.
- [Bölgesel Dünya Koordinatları ve Adresleme](docs/architecture/regional-world-addressing.md): coğrafi kimlikler, ebeveyn-çocuk sahipliği, grid/chunk dönüşümleri, komşuluk ve sınır sözleşmeleri.
- [ADR-0007 — Dünya Yerel Grid Adresleme](docs/decisions/ADR-0007-world-grid-addressing.md): Aşama 3'ün bağlayıcı adresleme ve coğrafi sahiplik kararları.

- [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Belgesi](docs/architecture/world-time-core-complete.md): Aşama 1–8'in tek kanonik teknik başvuru noktası.
- [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](docs/decisions/ADR-0005-world-time-and-action-time.md): Zaman ve aksiyonlarla ilgili temel mimari kararlar.
- [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](docs/decisions/ADR-0006-development-stage-governance-and-core-invariants.md): Aşama yönetimi, kabul disiplini ve değiştirilemez çekirdek kuralları.

Zaman çekirdeğiyle ilgili yeni çalışmalar önce kanonik belge ve ADR kayıtlarıyla karşılaştırılmalıdır. Tamamlanmış aşamalar, açık bir mimari gerekçe ve karar olmadan yeniden başlatılmamalı veya tekrar uygulanmamalıdır.
