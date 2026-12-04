# GY-06 — İklim ve Biyomlar Kabul Kaydı

- Durum: **KABUL EDİLDİ**
- Tarih: 2026-12-04
- Repository: `trippes/eldoria_c-`
- Kod dalı: `feature/climate-biomes`
- Mimari belge dalı: `docs/foundation`
- Son kod değişikliği: `99240243795df0032376bc3b39657ca9afef9746`
- Son CI/workflow commit'i: `02f43d69ffef84fc2e81b814d91bc9bb1f8afab3`
- Dört yapılandırmalı nihai CI: https://github.com/trippes/eldoria_c-/actions/runs/47354079996

## 1. Kapsam ve mimari uyum

GY-06, GY-05 `MacroGeography` örnek kafesini kullanarak dört mevsimlik sıcaklık, yağış ve kuraklık/nemlilik alanları üretir; kara örneklerini 12 temel biyomdan biriyle sınıflandırır. Çalışma, `feature/climate-biomes` dalında yürütüldü. Kod dalına `docs/` klasörü eklenmedi; mimari belgeler bu ayrı kayıtla `docs/foundation` dalında güncellendi.

Onaylı mimari kararlar değiştirilmedi:

- Deterministik sabit nokta/tamsayı iklim matematiği.
- Bağımsız RNG domain'leri: `stage6.climate.temperature.v1` ve `stage6.climate.precipitation.v1`.
- Dört mevsimin ayrı sıcaklık ve yağış alanları.
- Deniz nemi, denize uzaklık, yükselti, mevsimsel hâkim rüzgâr, orografik kaldırma ve yağmur gölgesi etkileri.
- 12 temel kara biyomu; deniz örnekleri biyom sınıflandırması dışında.
- Mevcut GenerationGraph ve GenerationContext; tek iş parçacıklı deterministik yürütüm.
- Simulation, WorldClock, SDL, App veya renderer bağımlılığı yok.
- Fiziksel sıcaklık, mesafe veya yağış birimi iddiası yok.

## 2. Kapı kapanışları

| Kapı | Kapsam | Sonuç |
|---:|---|---|
| 0 | Başlangıç, dal ve mevcut altyapı denetimi | KAPANDI |
| 1 | Veri tipleri, sabit nokta ve konfigürasyon | KAPANDI |
| 2 | Coğrafi yardımcı alanlar ve mevsimsel sıcaklık | KAPANDI |
| 3 | Yağış, rüzgâr, orografik kaldırma ve yağmur gölgesi | KAPANDI |
| 4 | Türetilmiş iklim indeksleri ve 12 biyom sınıflandırması | KAPANDI |
| 5 | Typed artifact, canonical serialization/hash ve GenerationGraph | KAPANDI |
| 6 | Benchmark, bellek, kalite kontrolleri, CI ve kapanış | KAPANDI |

Gate 5'in son mimari doğrulamasında üretim fonksiyonu artık doğrudan `MacroGeography` referansı almıyor. Girdi, `GenerationContext` içindeki `macro_geography` typed output anahtarından okunuyor; çıktı `climate_biomes` typed output anahtarına yazılıyor. Eksik ve yanlış türde girdi için negatif testler mevcut.

## 3. Test ve çapraz platform kanıtı

Nihai workflow run **#444** tüm beş işi başarıyla tamamladı:

- Ubuntu Debug
- Ubuntu Release
- Windows MSYS2 UCRT64 Debug
- Windows MSYS2 UCRT64 Release
- C++ formatting and static analysis

Dört derleme/test yapılandırmasının her birinde **267/267 CTest** başarılıdır. Bu kapsam GY-04 GenerationGraph ve GY-05 MacroGeography regresyonlarını da içerir.

İklim/biyom testleri; dört mevsim alanlarını, 12 biyomun pozitif fixture'larını, eşik sınırlarını, deniz/kara ayrımını, sınıflandırma önceliğini ve fallback davranışını doğrular. Aynı seed/config/girdi için tekrarlanabilirlik, canonical içerik hash'i, metadata hash davranışı, bağımsız RNG alanları, geçersiz config ve taşma durumları test kapsamındadır. Golden canonical content hash fixture'ı dört CI ortamında çalıştırılır.

Kalite kontrolleri:

- `clang-format --dry-run --Werror tests/generation/climate_biomes_benchmark.cpp` başarılıdır.
- `clang-tidy`, `climate_fields.cpp`, `climate_precipitation.cpp`, `biome_classification.cpp` ve `climate_biomes.cpp` üzerinde başarılıdır.
- `clang-tidy` kontrolünde son çalışmada GY-06 kullanıcı kodu için uyarı kalmamıştır; sistem/bağımlılık başlıklarından gelen uyarılar filtrelenmiştir.
- Format kontrolünün bu kapanışta doğrudan benchmark kaynak dosyasını kapsadığı not edilmelidir; tüm tarihsel GY-06 kaynak dosyaları topluca yeniden biçimlendirilmemiştir.

## 4. Performans ve tepe bellek ölçümleri

Benchmark profilleri: 128×64, 512×256 ve 2048×1024. Her profil ayrı süreçte çalışır. Süreler makro coğrafya üretimi, GY-06 iklim/biyom üretimi ve toplam pipeline olarak ayrı kaydedilir. Tepe süreç belleği işletim sistemi ölçümünden alınır; GY-05 benchmark sonuçları GY-06 ölçümü yerine kullanılmamıştır.

| Ortam | Profil | Makro coğrafya | İklim/biyom | Toplam pipeline | Tepe süreç belleği |
|---|---|---:|---:|---:|---:|
| Ubuntu Debug | 128×64 | 6 ms | 22 ms | 29 ms | 5.9 MiB |
| Ubuntu Debug | 512×256 | 130 ms | 356 ms | 486 ms | 37.6 MiB |
| Ubuntu Debug | 2048×1024 | 2651 ms | 5691 ms | 8342 ms | 555.6 MiB |
| Ubuntu Release | 128×64 | 1 ms | 3 ms | 4 ms | 5.7 MiB |
| Ubuntu Release | 512×256 | 25 ms | 55 ms | 80 ms | 37.4 MiB |
| Ubuntu Release | 2048×1024 | 522 ms | 932 ms | 1454 ms | 555.3 MiB |
| Windows Debug | 128×64 | 6 ms | 19 ms | 25 ms | 7.1 MiB |
| Windows Debug | 512×256 | 116 ms | 308 ms | 424 ms | 38.5 MiB |
| Windows Debug | 2048×1024 | 2455 ms | 4799 ms | 7255 ms | 533.0 MiB |
| Windows Release | 128×64 | 1 ms | 3 ms | 4 ms | 7.0 MiB |
| Windows Release | 512×256 | 23 ms | 47 ms | 71 ms | 38.4 MiB |
| Windows Release | 2048×1024 | 522 ms | 771 ms | 1293 ms | 532.9 MiB |

2048×1024 profili 2,097,152 örnek işler. Makro coğrafya ve iklim artifact örneklerinin toplam örnek depolama tahmini 208 MiB'tır; büyük profilin ölçülen tepe süreç belleği dört yapılandırmada yaklaşık 533–556 MiB aralığındadır. Bu ölçüm CI runner'larına aittir; kullanıcının fiziksel 4 GiB hedef makinesinde doğrudan ölçüm yapılmış değildir. Süreler donanım/runner değişkenliği nedeniyle performans eşiği olarak değil, gerçek ölçüm kaydı olarak değerlendirilir.

Benchmark raporları GitHub Actions artifact'ları olarak yüklenir. CI loglarında da her profilin ölçümleri yazdırılır.

## 5. Bilinen sınırlar

- Fiziksel 4 GiB hedef bilgisayarda doğrudan benchmark henüz yapılmadı.
- Wall-clock süreleri sabit kabul eşiği değildir; farklı runner donanımlarında değişebilir.
- `clang-format` kontrolü bu kapanışta yeni GY-06 benchmark kaynak dosyasına uygulanmıştır; eski GY-06 kaynaklarının tümüne toplu format dönüşümü yapılmamıştır.
- Superpowers aracı mevcut olmadığı için bağımsız Superpowers denetimi yapıldığı iddia edilmemiştir.
- Mimari sözleşme değişikliği yapılmadı; ADR-0009 kararları korundu.

## 6. Nihai kabul

Tüm yedi kapının teknik çıktıları mevcut, dört zorunlu platform yapılandırması başarılı, her yapılandırmada 267 test başarılı ve üç boyutta GY-06'ya özgü süre/bellek ölçümleri kaydedilmiştir.

**GY-06 — İklim ve Biyomlar KABUL EDİLDİ.**

Son dört yapılandırma CI: https://github.com/trippes/eldoria_c-/actions/runs/47354079996
