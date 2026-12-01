# Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Kabul Kaydı

- Durum: **Teknik uygulama, denetim bulgusu düzeltmeleri ve zorunlu CI doğrulaması tamamlandı; bağımsız ayrı reviewer bulunamadı; resmî aşama kapanışı kullanıcı onayı bekliyor.**
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Dal: `feature/world-time-core`
- Bağlayıcı plan başlangıç HEAD'i: `dc7e156e51b53098a066ff1d97d01102cfbbd181`
- Son uygulama commit'i: `a8156595ee9fab3fa158f0370292047a5bc27182`
- Son test-kapsamı commit'i: `b4f5be2228052e73adc579803cb45f1d0076af0e`
- Nihai kod/test CI: [GitHub Actions #46666259262](https://github.com/trippes/eldoria_c-/actions/runs/46666259262)

## 1. Teslim edilen dosyalar

Yeni dosyalar:
- `include/eldoria/simulation/time_skip_controller.hpp`
- `src/simulation/time_skip_controller.cpp`
- `tests/simulation/time_skip_tests.cpp`
- `docs/architecture/stage-6-event-based-time-skip-design.md`
- `docs/architecture/stage-6-event-based-time-skip-acceptance.md`

Güncellenen dosyalar:
- `include/eldoria/simulation/simulation_runtime.hpp`
- `src/simulation/simulation_runtime.cpp`
- `include/eldoria/simulation/simulation_scheduler.hpp`
- `include/eldoria/simulation/scheduled_event_pipeline.hpp`
- `CMakeLists.txt`
- `tests/CMakeLists.txt`

ADR-0005, ADR-0006, Aşama 4 kabul kaydı, Aşama 5 planı/kabul kaydı ve Aşama 6 bağlayıcı planı değiştirilmedi. Önceki aşamalara ait dosya silinmedi; plan HEAD'inden itibaren karşılaştırmada silinmiş dosya bulunmuyor.

## 2. Mimari ve uygulama kararları

- `TimeSkipRequest` beklenen başlangıç tick'ini, pozitif süre tick'ini ve isteğe bağlı requester kimliğini taşır.
- Saniye/dakika/saat dönüşümleri 60 Hz üzerinden tamsayı çarpımıyla yapılır. Sıfır süre, geçersiz birim, çarpım/target taşması ve stale başlangıç reddedilir.
- `TimeSkipResult` tamamlandı, kritik olayla kesildi, iptal edildi ve hata sonuçlarını ayırır; son başarılı commit tick'ini raporlar.
- `TimeSkipController`, yalnızca aynı `ScheduledEventPipeline` örneğiyle bağlı `SimulationRuntime` üzerinden çalışır. Pipeline erişimi salt okunurdur.
- Runtime'ın normal tick'i ve zaman atlama tick'i aynı ortak `execute_tick` yolunu, aynı yedi pipeline fazını ve aynı commit sınırını kullanır. Controller WorldClock'a hedef tick yazamaz.
- Segment sonu hedef tick ile scheduler'ın sıradaki Pending olay tick'inin küçüğüdür. Her tick'ten sonra scheduler tekrar sorgulanır; handler veya sistem tarafından eklenen daha erken gelecek olay yeni segment sınırı olur.
- Kritik sınıflandırıcı her olayın kendi handler'ından hemen önce çağrılır. Aynı tick'teki önceki handler'ların dünya bağlamında yaptığı değişiklikler sonraki olay sınıflandırmasına yansır.
- Kritik olayın handler'ı, aynı tick'in kalan olayları ve Post-simulation events fazı normal sırayla yürütülür. Yalnızca tick başarıyla commit edilip WorldClock ilerledikten sonra atlama kesilir.
- Faz hatası rollback; commit hatası fail-stop üretir. Controller otomatik retry yapmaz.
- İptal yalnızca tick commit sınırlarında uygulanır; daha önce commit edilmiş ilerleme korunur.
- İstek kabul edilmeden önce bağlı monoton saat son örnekten istek anına kadar örneklenir. Bu aralık tam tick borcu oluşturursa zaman atlaması reddedilir; carry ve kesirli kalıntı korunur.
- Gerçek zaman carry tick borcu atlama aralığına karıştırılmaz veya silinmez.
- Monoton baseline yalnızca atlama sonunda yenilenir; atlama sırasında harcanan duvar saati süresi sonraki normal carry'ye ikinci kez eklenmez.
- Bu aşamada eşdeğerliği kanıtlanmış toplu ilerleme sistemi bulunmadığından bütün tick'ler normal pipeline üzerinden yürütülür.

## 3. Test kapsamı

Yeni Catch2 kapsamı: **29 test vakası**. Önceki aşamaların 98 CTest vakası korunmuştur. Toplam CTest sayısı her yapılandırmada **127** olmuştur.

Yeni testler şunları kapsar:
- Saniye/dakika/saat dönüşümü; sıfır/geçersiz süre ve taşma.
- Hedef tick ve stale başlangıç doğrulaması.
- Olay bulunmayan aralık, tek olay, farklı tick'lerde olaylar ve aynı tick'te çoklu olay.
- Handler'ın geleceğe olay eklemesi ve yeni olay sınırının yeniden değerlendirilmesi.
- Deterministik sıra ve olayların tek kez tamamlanması.
- Kritik olmayan olaydan sonra devam; kritik olayın işlenip commit edildikten sonra kesilmesi.
- Aynı tick'te kritik ve sıradan olayların tamamlanması.
- Olay türü/payload/dünya bağlamına göre kritiklik; önceki sıralı handler'ın bağlam etkisinin sonraki sınıflandırmaya yansıması.
- Kritik olayın hedef tick ile aynı tick'e denk gelmesi.
- Normal tick yürütmesiyle WorldTick, scheduler pending snapshot/lifecycle, sistem izi, RNG devam durumu ve durum hash'i eşdeğerliği.
- Güvenli tick-by-tick fallback.
- İlk tick öncesi ve kısmi ilerleme sonrası iptal.
- Faz rollback, commit fail-stop, son başarılı tick ve otomatik retry olmaması.
- Pending real-time carry, pause ve pipeline sahipliği sınırları.
- İstek sınırında örneklenmemiş gerçek zamanın carry'ye alınması; tam tick borcunda reddetme ve kesirli carry'nin korunması.
- Atlama süresinin çift sayılmaması ve monoton baseline davranışı.
- Farklı epoch kullanan iki World Instance'ın bağımsız ilerlemesi.

Testlerde gerçek `sleep`, sistem saati veya render FPS kullanılmadı. Monoton saat senaryoları sahte saatle yürütüldü.

## 4. CI doğrulaması

Son kod/test commit'i `b4f5be2228052e73adc579803cb45f1d0076af0e` için GitHub Actions run `46666259262` başarılıdır:

| Yapılandırma | CMake configure | Build | CTest |
|---|---:|---:|---:|
| Ubuntu Linux Debug | Başarılı | Başarılı | 127/127 |
| Ubuntu Linux Release | Başarılı | Başarılı | 125/125 |
| Windows MSYS2 UCRT64 Debug | Başarılı | Başarılı | 125/125 |
| Windows MSYS2 UCRT64 Release | Başarılı | Başarılı | 125/125 |

Toplam: dört yapılandırmada 508 başarılı test çalıştırması. [Nihai kod/test CI kaydı](https://github.com/trippes/eldoria_c-/actions/runs/46666259262).

Geliştirme sırasında ilk iki CI denemesinde test beklentisi kaynaklı hatalar görüldü: saniye/tick birimi karışıklığı, hedef tick senaryosu ve hata enjeksiyonunun ilk tick'te gerçekleşmesi. Bunlar düzeltildi. Sonraki doğrulamalar ve nihai run başarılıdır; başarısız ilk denemeler saklanmamıştır.

## 5. Commit geçmişi

Bütün commit'ler yalnızca `feature/world-time-core` dalına, force push veya geçmiş yeniden yazımı olmadan gönderildi:

1. `d1f11712e98b8cdcab3a030156b084f5a590a42e` — ilk uygulama ve test/dokümantasyon iskeleti
2. `d7134c791ea2162318487c14c33362fc968df48a` — rollback ve eşdeğerlik testlerinin güçlendirilmesi
3. `199712fa014d43f6b5cb59cd55f292bf4453860c` — kritik hedef tick test biriminin düzeltilmesi
4. `bccc078856f48a5c1643d39dae8e33adf24242af` — olay handler'ı öncesi kritik sınıflandırma
5. `af3afd3a68375ca4cf46214044a71fb485dbdfb9` — yalnızca commit edilmiş segmentlerin sayılması
6. `cd3d29b009dfd8dc49da32f9716ff08ef2313250` — monoton baseline ve carry güvenliği
7. `e983777c3283642fb4fe2d1c60560c72ae60b67d` — kesirli carry regresyon testi
8. `09e2713825fdfcd87ba533978e5b3a7e181e64bb` — pipeline erişiminin salt okunur yapılması
9. `5faaec7d15855980c2d005c2e1da81ad9a7a9122` — aynı tick olaylarının sıralı bağlamla sınıflandırılması
10. `f0a0cef7377f11c27385b0aff5d58faf778a08d3` — stale istek sonucunda hedef tick'in korunması
11. `f2a81bee4e479efb08aed96f76b5b0ec337db45d` — istek sınırındaki örneklenmemiş zaman için RED regresyon testleri
12. `a8156595ee9fab3fa158f0370292047a5bc27182` — istek sınırında monotonic örnekleme ve carry kaybının giderilmesi
13. `b4f5be2228052e73adc579803cb45f1d0076af0e` — pending event payload'ın eşdeğerlik snapshot/hash testlerine eklenmesi

## 6. Teknik ikinci inceleme ve bağımsız denetim

Superpowers `requesting-code-review`, `systematic-debugging`, `test-driven-development` ve `verification-before-completion` becerilerinin kontrol listeleri kullanılarak ek bir salt-okunur kod incelemesi yapıldı. Bu inceleme ayrı bir reviewer ajanı tarafından yürütülmediğinden bağımsız denetim değildir. İncelemede ele alınan konular:
- WorldClock'un yalnızca Runtime commit'iyle ilerlemesi.
- Runtime'ın normal/time-skip ortak tick yolu.
- Scheduler sıralaması, olay yaşam döngüsü ve pipeline fazları.
- Aynı tick olaylarının tamamlanması ve kritik kesilme sırası.
- Faz rollback ve commit fail-stop.
- Taşma, stale request, pending carry ve monotonic baseline.
- Normal simülasyon eşdeğerliği ve çoklu World Instance izolasyonu.
- Önceki aşama dosyalarının/kararlarının korunması.

İncelemede bulunan ve giderilen test/semantik bulguları bu kaydın CI bölümünde belirtilmiştir. Son uygulama CI'sinde engelleyici derleme veya test hatası yoktur.

**Bağımsız denetim sınırı:** Superpowers becerileri erişilebilirdi; ancak bu oturumun araç yüzeyinde ayrı reviewer subagent dispatch özelliği bulunmadığından bağımsız reviewer çalıştırılamadı. Yapılan inceleme Superpowers rehberli aynı-oturum kod incelemesidir; bağımsız denetim veya ayrı ajan onayı olarak sunulmaz. Ayrıntılı bulgular [Aşama 6 teknik inceleme raporunda](stage-6-technical-review.md) kayıtlıdır.

## 7. Açık sınırlar ve kapsam dışı konular

- Toplu ilerleme uygulanmadı. Uzun zaman atlamaları tick-by-tick yürütüldüğünden büyük aralıklar CPU açısından pahalı olabilir; eşdeğerlik kanıtlanmadan hızlı yol eklenmeyecektir.
- API bu aşamada senkron çalışır; UI/frame-budget entegrasyonu bu aşamanın kapsamı değildir.
- Gerçek savaş, sağlık, NPC, oyuncu tehlikesi veya kritik oyun olayı kaynakları eklenmedi. Yalnızca genişletilebilir sınıflandırma sözleşmesi sağlandı.
- ActionSystem, uyku/dinlenme/bekleme ve faaliyet oyun kuralları Aşama 7 kapsamındadır.
- Save/load, persistence, migration ve devam eden atlama isteğinin saklanması Aşama 8 kapsamındadır.
- SDL3, UI, ses, bildirim, offline ilerleme ve genel hız çarpanı eklenmedi.
- Bu çalışma ortamında yerel depo checkout'u/yerel çalışma ağacı görünür değildi. Bu nedenle kullanıcının makinesindeki commit edilmemiş yerel dosyalar için `git status` doğrulaması yapılamadı. Uzak GitHub dalı ve commit geçmişi doğrulandı.

## 8. Nihai teknik değerlendirme

Aşama 6'nın uygulama kapsamı, 29 yeni test, önceki 98 testin korunması, dokümantasyon ve dört zorunlu CI yapılandırması tamamlandı. Son kod/test commit'i dört yapılandırmada 127/127 test ile doğrulandı. İncelemede tespit edilen carry kaybı ve pending event payload test kapsamı bulguları giderildi.

Teknik uygulama sonucu: **başarılı**.
Bağımsız ayrı reviewer sonucu: **çalıştırılamadı; bu nedenle bağımsız denetim iddiası yok**.
Superpowers rehberli teknik inceleme sonucu: **iki bulgu giderildi; açık kritik/önemli bulgu kalmadı**.
Resmî aşama kapanışı: **kullanıcı onayı bekliyor**.

Bu kayıt teknik uygulama ve doğrulama kanıtıdır. Aşama 6'nın resmî kapanışı kullanıcı onayı olmadan yapılmayacak; Aşama 7 başlatılmayacaktır.
