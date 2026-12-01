# Aşama 6 — Teknik Kod İncelemesi

- Depo: `trippes/eldoria_c-`
- Dal: `feature/world-time-core`
- İnceleme başlangıç noktası: `8d1a973ca6ce80e0f7de454c44e8be5b706afd2a`
- Son kod/test commit'i: `b4f5be2228052e73adc579803cb45f1d0076af0e`
- İnceleme tarihi: 2026-12-01
- Kapsam: Aşama 6 planı, ADR-0005/0006, zaman çekirdeği tasarımı, Aşama 4 scheduler/pipeline, Aşama 5 takvim sahipliği, TimeSkipController, Runtime entegrasyonu, Catch2 testleri ve CMake/CTest yapılandırması.

## 1. İnceleme yöntemi ve araç sınırı

Superpowers'ın şu becerileri kullanıldı:
- `requesting-code-review`: plan uyumu, mimari, hata yönetimi, test ve üretime hazırlık kontrol listesi.
- `systematic-debugging`: bulgunun kök nedenini izleme ve tekrar üretme.
- `test-driven-development`: önce regresyon testleri ekleme, RED sonucunu gözleme, sonra düzeltme.
- `verification-before-completion`: başarı iddialarını yeni CI kanıtıyla doğrulama.

Superpowers beceri yönergeleri ayrı bir reviewer subagent dispatch edilmesini öngörür. Bu oturumun araç yüzeyinde subagent dispatch aracı bulunmadı. Bu nedenle ayrı bir ajan veya insan reviewer çalıştırılmadı. Bu belge **Superpowers rehberli aynı-oturum teknik incelemesidir; bağımsız denetim raporu değildir.**

Context7 ile resmi dokümantasyon çapraz kontrolü:
- `/catchorg/catch2`: Catch2 v3 `catch_discover_tests` ile test vakalarının CTest'e keşfedilip kaydedilmesi.
- `/kitware/cmake`: `enable_testing()` ve `add_test()` gereksinimleri.
- Projede `include(Catch)` + `catch_discover_tests(eldoria_time_tests)` ve üst seviyede `enable_testing()` kullanımı bu sözleşmeyle uyumludur.
- Kaynaklar: [Catch2 CMake integration](https://github.com/catchorg/Catch2/blob/devel/docs/cmake-integration.md), [CMake enable_testing](https://cmake.org/cmake/help/latest/command/enable_testing.html), [CMake add_test](https://cmake.org/cmake/help/latest/command/add_test.html).

## 2. Güçlü yönler

- WorldClock ilerlemesi Runtime'ın ortak tick/commit yolunda kalıyor; TimeSkipController doğrudan saat yazmıyor.
- Normal tick ve zaman atlama aynı yedi pipeline fazını kullanıyor.
- Scheduler olay sıralaması, yaşam döngüsü ve rollback checkpoint'i korunuyor.
- Kritik sınıflandırma her olayın handler'ından önce ve sıralı bağlamla yapılıyor.
- Kritik tick'in kalan olayları ve Post-simulation events fazı tamamlanıp commit edilmeden atlama kesilmiyor.
- Commit hatası fail-stop; otomatik retry yok.
- Toplu ilerleme eşdeğerliği kanıtlanmadığı için güvenli tick-by-tick yürütme kullanılıyor.
- CMake/Catch2/CTest entegrasyonu Context7 belgeleriyle tutarlı.

## 3. Bulgular

### TS-01 — Önemli — İstek anına kadar örneklenmemiş gerçek zaman kaybı

- İlk tespit edilen dosya: `src/simulation/time_skip_controller.cpp`
- Kök neden: Denetleyici, yalnızca `pending_ticks()` değerini kontrol edip zaman atlama başlangıcında monoton baseline'ı yeniliyordu. Son Runtime örneği ile istek anı arasında geçen gerçek zaman henüz biriktiriciye alınmadıysa bu aralık baseline yenilenirken kayboluyordu. Kesirli tick de kaybolabiliyordu.
- RED kanıtı: `f2a81bee4e479efb08aed96f76b5b0ec337db45d` commit'indeki iki yeni regresyon testi, eski uygulamada GitHub Actions run [46665464386](https://github.com/trippes/eldoria_c-/actions/runs/46665464386) içinde başarısız oldu:
  - örneklenmemiş 20 ms aralığının bir tam tick borcu üretip isteği reddettirmesi,
  - örneklenmemiş 8 ms kesirinin zaman atlaması sonrasında 9 ms ile bir tick oluşturacak biçimde korunması.
- Düzeltme: `a8156595ee9fab3fa158f0370292047a5bc27182` commit'inde, bağlı monoton saat istek kabul edilmeden önce örnekleniyor. Tam tick borcu oluşursa istek reddediliyor ve carry korunuyor. Başlangıçta ikinci baseline reset kaldırıldı; yalnızca atlama sonunda baseline yenileniyor.
- Sonuç: **Giderildi.** Düzeltme CI run [46665855246](https://github.com/trippes/eldoria_c-/actions/runs/46665855246) ile dört yapılandırmada 127/127 test olarak doğrulandı.

### TS-02 — Küçük — Eşdeğerlik hash'i bekleyen olay payload'ını kapsamıyordu

- Dosya: `tests/simulation/time_skip_tests.cpp`
- Sorun: Pending event karşılaştırması kimlik/sıralama/tür alanlarını kontrol ediyordu; durum hash'i payload schema sürümü ve byte içeriğini hash'lemiyordu. Böylece snapshot eşdeğerliği iddiası payload alanı için eksik kalıyordu.
- Düzeltme: `b4f5be2228052e73adc579803cb45f1d0076af0e` commit'inde bekleyen olay test payload'ı boş olmayan bir byte içeriyor; doğrudan snapshot karşılaştırması schema ve byte dizisini kontrol ediyor; kanonik hash de olay türü, schema sürümü ve payload byte'larını içeriyor.
- Sonuç: **Giderildi.** Son kod/test CI run [46666259262](https://github.com/trippes/eldoria_c-/actions/runs/46666259262) dört yapılandırmada 127/127 test ile başarılı.

## 4. Kontrol edilen mimari başlıklar

- WorldClock yetkisi: Runtime dışından ilerletilemiyor.
- Runtime entegrasyonu: aynı `execute_tick` yolu.
- Scheduler sıralaması: `(scheduled_tick, priority, stable_sequence)`.
- Pipeline fazları: yedi faz sırası korunuyor.
- Kritik olay: handler öncesi sınıflandırma; aynı tick'in tamamı ve commit sonrasında kesilme.
- Taşma: süre çarpımı, hedef tick ve tick artışı kontrollü.
- Rollback/fail-stop: faz hatası rollback; commit hatası fail-stop; retry yok.
- Instance izolasyonu: saat ve scheduler instance başına bağımsız.
- Takvim: salt okunur projeksiyon; epoch dünya tick ilerlemesini değiştirmiyor.
- CMake/CTest: test discovery ve kayıt akışı resmi belgelerle uyumlu.

## 5. İnceleme dışında bırakılan davranışlar

- ActionSystem, uyku/dinlenme/bekleme oyun kuralları: Aşama 7.
- Save/load, persistence, migration: Aşama 8.
- Gerçek savaş/sağlık/NPC/tehlike olay kaynakları: bu aşamanın kapsamı dışında.
- UI, SDL3, ses, bildirim, offline ilerleme ve genel hız çarpanı: bu aşamanın kapsamı dışında.
- Çoklu iş parçacığı: çekirdek scheduler/pipeline tasarımı tek iş parçacıklı.

## 6. Sonuç

Bu incelemede bir önemli davranış hatası ve bir küçük test kapsamı eksiği tespit edildi; ikisi de regresyon testiyle giderildi. Son kod/test commit'i dört CI yapılandırmasında 127/127 test geçti.

**Aynı-oturum teknik inceleme kararı:** Giderilmemiş kritik veya önemli bulgu tespit edilmedi.

**Bağımsız denetim kararı:** Ayrı reviewer subagent çalıştırılamadığı için bağımsız denetim tamamlanmış sayılmaz. Kullanıcıya bağımsız onay verilmiş gibi sunulamaz.
