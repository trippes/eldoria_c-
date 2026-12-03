# Aşama 4 — Prosedürel Üretim Çekirdeği
- Uygulama dalı: `feature/procedural-generation-core`
- Mimari referans: `docs/foundation`
- Bağlayıcı plan: `docs/architecture/procedural-generation-core-plan.md`
- Durum: TAMAMLANDI — mimari planın kapsamı uygulandı; dört zorunlu CI yapılandırması başarılı.

## Sorumluluk ve bağımlılık sınırı
Generation, World Foundation'ın üzerinde yer alır. CMake hedefi `eldoria::generation`, `eldoria::world` hedefine PUBLIC bağımlıdır; World Foundation yalnızca Core'a bağlı kalır. Generation; SimulationRuntime, WorldClock, Scheduler, ActionSystem, App, SDL veya renderer katmanlarına bağlanmaz.
Bu çekirdek dünya geometrisi, iklim, biyom, ekoloji, yerleşim veya tarih üretmez. Tek iş parçacıklı üretim grafiği ve gelecekteki üreticilerin kullanacağı ortak sözleşmeleri sağlar.

## Seed ve stream sözleşmesi
Dünya seed'i 64 bit sabit genişlikli bir girdidir; RNG continuation state değildir. Her üretim aşaması kendi kararlı alan kimliğini kullanarak bağımsız akış türetir. Türetme algoritması `eldoria-fnv1a64-splitmix64-v1` olarak sürümlenmiştir:
1. Alan adı FNV-1a 64-bit ile hash edilir.
2. Dünya seed'i ve alan hash'i SplitMix64 finalizer ile karıştırılır.
3. RNG seed'i ve PCG32'nin kabul ettiği 63 bit stream kimliği ayrı sabitlerle türetilir.
Akış türetimi çağrı sırasına, RNG tüketim miktarına, thread sırasına, pointer değerlerine veya container iterasyonuna bağlı değildir. PCG32'nin mevcut `pcg32-xsh-rr-v1` algoritması değiştirilmemiştir. Bu türetme kriptografik değildir; hash çakışmalarına karşı matematiksel garanti vermez.

## Configuration, Definition ve Instance
- `world::WorldDefinition`: mevcut World Foundation tipi; WorldId, sonlu grid sınırları ve chunk boyutlarını taşır.
- `GenerationConfiguration`: dünya seed'i, World Definition, config schema sürümü, generator kimliği ve generator semantik sürümünü bir araya getirir. Üretim öncesi doğrulanır.
- `WorldInstance`: ayrı çıktı zarfıdır; World Definition kopyasını ve üretim metadata'sını taşır. Canlı simülasyon durumu veya coğrafi içerik bu aşamada oluşturulmaz.
Desteklenen config schema sürümü şu an 1'dir. Bilinmeyen sürümler sessizce kabul edilmez.

## Stage, context ve output sözleşmesi
Her `GenerationStage` kararlı bir metinsel kimlik, açık bağımlılık listesi ve `execute(GenerationContext&)` fonksiyonu sağlar. Stage'ler RNG'yi globalden almaz; kendi kararlı kimliğiyle context üzerinden üretir. Tipli çıktılar açık anahtarlı context artifact deposuna move-in olarak yazılır ve paylaşımlı yaşam süresiyle tutulur; move-only büyük veri türleri de saklanabilir. Output anahtarları ikinci kez yazılamaz; bulunmayan anahtar ve tür uyuşmazlığı Core Error sözleşmesiyle raporlanır.

## Deterministik graph
Graph çalıştırılmadan önce config, stage kimlikleri, bağımlılıklar, yinelenen bağımlılıklar ve döngüler doğrulanır. Geçerli graph Kahn topolojik sıralamasıyla yürütülür; aynı anda hazır olan düğümler leksikografik stage ID sırasıyla seçilir. İlk uygulama tek iş parçacıklı ve fail-fast'tir. Bir stage veya graph doğrulaması hata verdiğinde sonraki stage'ler çalıştırılmaz; hata Core Error ve stage/graph bağlamını içeren Diagnostic ile raporlanır.

## Test ve kabul kanıtı
Generation testleri seed türetme, alan bağımsızlığı, config sürümü ve World Definition doğrulaması, World Instance metadata'sı, graph sırası, duplicate/missing/cycle hataları, fail-fast diagnostic, typed output ve farklı seed davranışlarını kapsar.
GitHub Actions çalışması [47118837374](https://github.com/trippes/eldoria_c-/actions/runs/47118837374), test edilen commit `ece9ed4d4fe3738bc536f162a260b69d46f3ad69` üzerinde dört zorunlu işi başarıyla tamamladı:

| Platform | Yapılandırma | Derleme | CTest |
|---|---|---|---|
| Ubuntu | Debug | Başarılı | 212/212 |
| Ubuntu | Release | Başarılı | 212/212 |
| Windows MSYS2 UCRT64 | Debug | Başarılı | 212/212 |
| Windows MSYS2 UCRT64 | Release | Başarılı | 212/212 |

Generation'a ait yedi test senaryosu her yapılandırmada geçti. Mevcut Core, World ve zaman çekirdeği regresyon testleri de aynı CTest çalışmasına dahildir.

## Bilinen sınırlar
- Stream türetme hash tabanlıdır; 64 bit alan hash'i çakışması teorik olarak mümkündür.
- Cross-platform determinism bu çekirdekteki tamsayı seed türetme ve PCG32 sözleşmesiyle sınırlıdır; gelecekteki kayan nokta üreticileri ayrıca tanımlanmalıdır.
- Paralel graph yürütümü, streaming, cache ve dünya üretim algoritmaları kapsam dışıdır.
- `WorldInstance` bu aşamada metadata/definition zarfıdır; coğrafi içerik ve canlı simülasyon durumu sonraki sistemlerin sorumluluğudur.
