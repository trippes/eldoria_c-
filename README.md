# Eldoria

Eldoria, C++20 ile geliştirilen bağımsız bir yaşayan dünya rol yapma ve simülasyon oyunudur.

Bu depo, Eldoria oyununun C++ uygulamasını içerir. Oyunun dünya simülasyonuna temel oluşturan **Dünya Zamanı Çekirdeği** tamamlanmıştır. Çekirdek, her dünya oturumu için tek zaman otoritesi ve oyun sistemlerinin ortak, deterministik yürütme altyapısını sağlar.

## Mevcut geliştirme durumu

- **Dünya Zamanı Çekirdeği: Aşama 1–8 tamamlandı.**
- **Core Foundation (Aşama 2): TAMAMLANDI.** Uygulama, bağımsız Core testleri ve dört zorunlu CI yapılandırmasının doğrulaması başarılıdır.
- **Bölgesel dünya koordinatları ve adresleme (Aşama 3): TAMAMLANDI.** Coğrafi güçlü kimlikler, ebeveyn-çocuk kayıtları, sonlu dünya sınırları, grid/chunk adresleme ve komşuluk sözleşmeleri uygulandı; dört zorunlu CI yapılandırması başarılı oldu.
- **Prosedürel üretim çekirdeği (Aşama 4): TAMAMLANDI.** Seed/alt akış türetme, Generation Configuration, stage arayüzü, deterministik graph, World Instance metadata zarfı ve bağımsız Catch2 hedefi eklendi. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release doğrulamaları başarılı; her yapılandırmada 212/212 test geçti. Dünya algoritmaları bu aşamanın kapsamı dışındadır.
- **GY-08 — Kaynaklar ve Doğal Döngüler:** Evrensel 48 tür kataloğu, deterministik kaynak dağılımı, günlük stok ledger'ı, SaveGame SnapshotParticipant köprüsü ve mevsimsel su döngüsü sağlayıcısının kod/API kapsamı tamamlandı. 34 biyolojik olmayan tür etkin; 14 biyolojik tür GY-07 harvest/yield sağlayıcısı gelene kadar kapalıdır. Run #590'da Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release derleme ve CTest işleri başarılıdır. clang-format kalite kapısı başarısız olduğu için clang-tidy çalıştırılmamıştır; benchmark ve 4 GiB peak RSS ölçümleri kullanıcı kısıtlaması nedeniyle çalıştırılmamıştır. Bu nedenle uygulama tamamlanmış, resmî teknik kabul kalite ve performans kanıtları beklemede olarak kaydedilmiştir. Ayrıntı: [GY-08 Kabul Kaydı](docs/architecture/stage-8-natural-resources-cycles-acceptance.md).
- Çekirdek, mevcut onaylanmış kapsamıyla kapatılmıştır; yeni bir zaman çekirdeği aşaması tanımlanmamıştır.
- Zaman çekirdeğinin kanonik mimari kaydı [docs/foundation dalındaki Birleşik Dünya Zamanı Çekirdeği Belgesi](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/architecture/world-time-core-complete.md) içindedir.
- Bağlayıcı mimari değişmezler [ADR-0006](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/decisions/ADR-0006-development-stage-governance-and-core-invariants.md), zaman ve aksiyon kararları ise [ADR-0005](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/decisions/ADR-0005-world-time-and-action-time.md) içinde tutulur.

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

Aşama 4 kod ağacının doğrulandığı commit `ece9ed4` üzerinde GitHub Actions çalışması başarılıdır. Dört zorunlu platform/yapılandırma kombinasyonunun tamamında derleme ve CTest başarılı olmuş, her birinde 212/212 test geçmiştir.

| Platform | Yapılandırma | Sonuç |
|---|---|---|
| Ubuntu Linux | Debug | Başarılı — 212/212 |
| Ubuntu Linux | Release | Başarılı — 212/212 |
| Windows (MSYS2 UCRT64) | Debug | Başarılı — 212/212 |
| Windows (MSYS2 UCRT64) | Release | Başarılı — 212/212 |

[GitHub Actions — Aşama 4 dört yapılandırma doğrulaması](https://github.com/trippes/eldoria_c-/actions/runs/47118837374)

Generation'a ait yedi Catch2 test senaryosu; mevcut Core, World ve zaman çekirdeği testleriyle birlikte çalıştırılmıştır. Ayrıntılı kapsam ve teknik sınırlar [Aşama 4 uygulama kaydında](docs/architecture/procedural-generation-core-implementation.md) açıklanır.

## Uygulama hedefi

CMake, `eldoria_app` adlı minimal uygulama yürütülebilirini ve `eldoria::generation` adlı bağımsız prosedürel üretim kütüphanesini üretir. Generation, `eldoria::world` ve dolaylı olarak `eldoria::core` katmanlarına bağlıdır; SimulationRuntime, WorldClock, App, SDL veya renderer katmanlarına bağlı değildir. `eldoria_app` hâlen yalnızca proje iskeletini doğrulayan başlangıç kabuğudur.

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

- [Aşama 4 — Prosedürel Üretim Çekirdeği Uygulama Kaydı](docs/architecture/procedural-generation-core-implementation.md): seed/stream türetme, yapılandırma ve sürümleme, stage/context, deterministik graph, test kapsamı ve bilinen sınırlar.
- [Geliştirme Yol Haritası](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/roadmap/development-roadmap.md) ve [Aşama 4 Uygulama Planı](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/architecture/procedural-generation-core-plan.md), bu dalda kod değişikliği yapılmadan kullanılan bağlayıcı mimari referanslardır.
- [Core Foundation](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/architecture/core-foundation.md) ve [Bölgesel Dünya Koordinatları ve Adresleme](https://github.com/trippes/eldoria_c-/blob/docs/foundation/docs/architecture/regional-world-addressing.md), mevcut Core/World sözleşmelerinin referanslarıdır.

Uygulama kodu yalnızca `feature/procedural-generation-core` dalında tutulur. `docs/foundation` yalnızca mimari ve yol haritası referansıdır.
