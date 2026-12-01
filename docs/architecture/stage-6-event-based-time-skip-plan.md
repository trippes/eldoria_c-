# Aşama 6 — Olay Tabanlı Zaman Atlaması Geliştirme Planı

- Durum: Plan
- Tarih: 2026-12-01
- Depo: trippes/eldoria_c-
- Hedef dal: feature/world-time-core
- Ön koşullar: Aşama 1–5 teknik kabulü ve Aşama 5 kullanıcı kapanış onayı
- Dayanaklar:
  - [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
  - [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)
  - [Dünya Zamanı Çekirdeği — Teknik Tasarım](world-time-core-design.md)
  - [Aşama 4 — Zamanlanmış Olay Sistemi Kabul Kaydı](stage-4-scheduled-events-acceptance.md)
  - [Aşama 5 — Dünya Takvimi Uygulama ve Kabul Kaydı](stage-5-world-calendar-acceptance.md)

## 1. Amaç

Aşama 6'nın amacı, açıkça talep edilen bir oyun içi süreyi dünya olaylarını atlamadan ve normal simülasyonla aynı kuralları koruyarak ilerletebilen olay tabanlı zaman atlaması altyapısını oluşturmaktır. Bu altyapı ileride uyku, dinlenme, bekleme ve uygun uzun süreli faaliyetler tarafından kullanılabilir. Bu aşama söz konusu oyun aksiyonlarını veya ActionSystem'i uygulamaz; bunlar Aşama 7 kapsamındadır.

Zaman atlaması gerçek zaman beklemesi veya genel amaçlı 2x/4x/8x hız çarpanı değildir. İstenen dünya zamanı aralığı, zamanlanmış olay ve simülasyon sistem sınırlarında işlenir. Yalnızca açıkça kritik olarak sınıflandırılmış olaylar zaman atlamasını keser.

ADR-0006 gereği bu aşama tek ve bütünlüklü geliştirme çalışmasıdır; alt aşamalara bölünmez. Tüm kabul kriterleri tamamlanmadan Aşama 7'ye geçilmez.

## 2. Korunacak mevcut durum ve değişmezler

Bu çalışma mevcut uygulamanın üzerine eklenir. Önceki aşamaların dosyaları, testleri, davranışları veya commit geçmişi silinemez, yeniden yazılamaz ya da toplu biçimde geri alınamaz. Başlangıç referansı Aşama 5 kapanış dokümantasyonu commit'i `90286d6f059108b9a354fdbb16ae03f94bc7f2af` ve onun içerdiği uygulama commit'i `77e7aaddee7176b32913caefe132bc24b7198aa5` olacaktır. Uzak dalın gerçek HEAD'i başlangıçta doğrulanmalı; dal bu commit'lerden ilerideyse yeni HEAD korunmalıdır. Bu SHA'lar dalı geriye taşımak veya üzerine yazmak için kullanılamaz.

Bağlayıcı değişmezler:
1. Her World Instance için tek zaman otoritesi `WorldClock`'tur.
2. `WorldClock` değerini yalnızca `SimulationRuntime`, başarılı simülasyon yürütmesinin commit sınırında ilerletir.
3. Normal simülasyon 60 Hz sabit tick çözünürlüğünü korur; 1 tick = 1/60 oyun içi saniyedir.
4. Biriken tick politikası `carry` olarak kalır; zaman borcu sessizce silinmez.
5. Zaman atlamasının olay kaynaklı kesilme politikası `critical` olarak kalır.
6. Zaman atlaması `WorldClock`'a doğrudan hedef tick yazamaz.
7. Normal simülasyon ve zaman atlaması aynı pipeline fazlarını, olay sıralamasını, sistem kurallarını ve durum geçişlerini kullanır.
8. C++20, SDL3 bağımsız Core/Simulation katmanları ve Windows/Linux uyumluluğu korunur.
9. Testler gerçek `sleep`, sistem saati veya render FPS'sine dayanmaz.
10. `WorldCalendar` salt okunur tarih projeksiyonu olmaya devam eder; ikinci bir zaman otoritesi oluşturmaz.
11. `SimulationScheduler` olay kimliği, stable sequence, yaşam döngüsü, sıralama, checkpoint/rollback ve fail-stop sözleşmeleri korunur.

Bu kurallardan biri uygulama ihtiyacıyla çelişirse kodlama öncesinde çelişki açıklanmalı ve gerekiyorsa yeni ADR kabul edilmelidir. Mevcut karar sessizce değiştirilemez.

## 3. Kapsam

Aşama kapsamında:
- `TimeSkipController` veya mevcut mimariye uygun eşdeğer koordinasyon bileşeni.
- Açık zaman atlama isteği ve sonuç veri sözleşmeleri.
- Mevcut WorldTick'ten hedef tick hesaplama ve taşma güvenliği.
- `SimulationRuntime` üzerinden yürütme; WorldClock'a doğrudan saat yazımı olmaması.
- `SimulationScheduler` bekleyen olaylarına göre zaman aralığını segmentlere ayırma.
- Her segmentte mevcut `SimulationPipeline` faz ve sırasını kullanma.
- Kritik olay sınıflandırması ve kesilme sonucu.
- Kritik olmayan olayları işleyip zaman atlamasına devam etme.
- İlerleme, tamamlanma, kesilme, iptal ve hata sonuçlarının açık raporlanması.
- Deterministik testler, dokümantasyon ve dört yapılandırmalı CI.

Aşama 6 ActionSystem'i oluşturmaz. Zaman atlama isteği, Aşama 7'deki aksiyon sisteminin kullanabileceği bağımsız çekirdek API olarak tasarlanır.

## 4. İstek ve hedef tick hesabı

Zaman atlama isteği en az beklenen başlangıç WorldTick değerini, istenen süreyi veya hedef WorldTick'i ve gerekliyse kararlı istek sahibi kimliğini taşımalıdır. Süre tabanlı istekler 60 Hz sözleşmesine göre tamsayı aritmetiğiyle hedef tick'e dönüştürülür. Takvim gösterimi bu hesabın zaman otoritesi değildir.

Kurallar:
- Sıfır veya geçersiz süre reddedilir.
- `current_tick + requested_duration` taşma güvenli hesaplanır.
- İstek başlangıç tick'i yürütme anındaki WorldClock ile uyuşmalıdır; eski istek sessizce farklı aralığa uygulanmaz.
- Hedef tick mevcut tick'ten ileri olmalıdır.
- Hedefe ulaşma `completed` sonucudur.
- Gerçek zaman beklemesi, genel hız çarpanı ve offline ilerleme eklenmez.

## 5. Olay tabanlı segmentleme ve yürütme

Zaman atlaması mevcut tick ile hedef tick arasını tek bir büyük saat güncellemesi olarak işlemez. Önerilen akış:
1. TimeSkipController mevcut WorldClock değerini ve isteğin başlangıç koşullarını doğrular.
2. SimulationRuntime isteği sahiplenir ve hedef tick'i doğrular.
3. SimulationScheduler üzerinden sıradaki bekleyen olay tick'i sorgulanır.
4. İlerleme aralığı hedef tick veya sıradaki olay sınırından hangisi önceyse ona göre belirlenir.
5. Aralık mevcut SimulationPipeline faz/sıra sözleşmesiyle işlenir. Olayın vadesi geldiği tick'te Due-events ve Post-simulation events kuralları normal pipeline üzerinden uygulanır.
6. Handler'lar ve sistemler normal yürütmedeki aynı deterministik sıralamayı kullanır.
7. Kritik olay yoksa sonraki segmente devam edilir.
8. Hedefe ulaşılırsa tamamlanır; kritik olay varsa olayın bulunduğu tick başarıyla commit edildikten sonra kesilir.

Hedef tick'e zamanlanmış olaylar, mevcut pipeline sözleşmesindeki gibi o tick'e geçişin tanımlı olay fazında işlenir. Zaman atlaması fazları atlayamaz veya olayları başka sıraya taşıyamaz.

### 5.1. Toplu/özet ilerleme güvenliği

ADR-0005 ve teknik tasarım, normal tick yürütmesiyle eşdeğerliği kanıtlanabilen sistemlerde toplu ilerlemeye izin verir. Aşama 6 bu olanağı açık bir sözleşmeye bağlamalıdır:
- Sistem aralık bazlı ilerlemeyi açıkça desteklediğini bildirmedikçe güvenli varsayılan tick tick normal yürütmedir.
- Toplu ilerleme yalnızca aynı başlangıç durumu ve girdilerde normal tick yürütmesiyle aynı gözlemlenebilir sonucu ürettiği testlerle güvence altındaysa kullanılabilir.
- Toplu ilerleme sırasında scheduler'a bildirilmemiş ara olay üretilemez. Ara olay sınırları önceden bildirilir veya sistem toplu ilerlemeye uygun olmadığını belirtir.
- Toplu ilerleme deterministik olmalı; duvar saati, gerçek sleep, platforma bağlı davranış veya sırasız container dolaşımı kullanmamalıdır.
- Eşdeğerlik kanıtlanamıyorsa normal tick yürütmesine dönülür.
- Performans amacıyla simülasyon kuralı atlanamaz veya yaklaşıklaştırılamaz.

Toplu ilerleme API'sinin mevcut pipeline transaction/commit sözleşmesine bağlanması uygulama öncesi kod incelenerek kesinleştirilmelidir. WorldClock'u doğrudan değiştiren ayrı fast-forward yolu oluşturulamaz. Gerekli görülürse ADR-0005/ADR-0006 ile çelişki çözülmeden uygulamaya başlanmaz.

## 6. Kritik olay ve kesilme politikası

Kesilme politikası `critical`'dır. Her zamanlanmış olay atlamayı durdurmaz. Kritiklik yalnızca olay türüne sabitlenmemelidir; aynı tür bir olay bir durumda oyuncuyu etkileyebilir, başka durumda uzak ve önemsiz olabilir. Sınıflandırma, olay kaydı ve gerekli salt okunur dünya bağlamını kullanan deterministik politika/handler sözleşmesiyle yapılmalıdır.

Kritik olay örnekleri: oyuncuya doğrudan saldırı, oyuncunun bulunduğu yerde doğrudan tehlike, oyuncunun hayatta kalmasını veya derhal müdahalesini gerektiren acil durum.

Kritik olmayan olay örnekleri: oyuncuyla doğrudan ilişkisi olmayan uzak bölge olayları ve oyuncunun müdahalesini gerektirmeyen sıradan dünya olayları.

Zorunlu davranışlar:
1. Kritik olmayan olaylar işlenir ve tek başına atlamayı kesmez.
2. Kritik olay normal olay/pipeline kurallarıyla işlenir; atlanmaz.
3. Kritik olayın bulunduğu tick başarıyla commit edildikten sonra atlama kesilir.
4. Aynı tick'te birden fazla olay varsa scheduler sıralaması korunur. Tick commit bütünlüğü için o tick'e ait gerekli olay/faz işlemleri tamamlanır; sonra kesilme raporlanır.
5. Hedefe ulaşma ve kritik olay nedeniyle kesilme ayrı sonuçlardır.
6. Handler/pipeline/commit hatası kritik kesilme değildir; mevcut rollback ve fail-stop sözleşmeleri uygulanır.
7. Kritiklik aynı girdilerde deterministik olmalıdır.

Gerçek savaş, sağlık, düşman veya tehlike sistemleri bu aşamada uygulanmaz; yalnızca gelecekte kritik olay bildirebilecek genişletilebilir sözleşme sağlanır.

## 7. İptal, hata ve kısmi ilerleme

Bir zaman atlaması birden fazla başarılı simülasyon commit'i içerebilir; isteğin tamamı tek atomik dünya transaction'ı sayılmaz.
- Açık çağıran iptali güvenli tick/segment commit sınırında uygulanabilir.
- İptal, daha önce commit edilmiş ilerlemeyi geri almaz.
- Son başarıyla commit edilmiş tick korunur ve sonuçta raporlanır.
- Faz hatasında Aşama 4 scheduler checkpoint/rollback sözleşmesi uygulanır.
- Commit hatasında SimulationRuntime fail-stop kalır; otomatik retry yapılmaz.
- Denetleyici hata sonrasında saati ilerletmez veya başarısız segmenti kendiliğinden tekrar yürütmez.
- Sonuç; hedef tick, son başarılı tick, durma nedeni ve hata bilgisini ayırt eder.
- İptal, kritik olay ve teknik hata ayrı sonuç türleridir.

## 8. Aşama 7 ve 8 ile sınırlar

Aşama 6'da yapılmayacaklar:
- ActionSystem ve oyuncu/NPC aksiyon yaşam döngüsü.
- Uyku, dinlenme, bekleme veya üretim aksiyonlarının oyun kuralı uygulamaları.
- NPC, savaş, sağlık, ekonomi, tarım, ekoloji veya fraksiyon sistemleri.
- Kritik olayların gerçek oyun içeriği ve savaş/tehlike kaynakları.
- Save/load, persistence, migration ve devam eden zaman atlaması isteğinin kayıt/yükleme desteği.
- UI, animasyon, ses, bildirim veya SDL3 entegrasyonu.
- Genel hız çarpanı ve offline ilerleme.

Aşama 7, ActionSystem'in bu aşamanın zaman atlama sözleşmesini kullanmasını; Aşama 8 ise persistence sorumluluklarını ele alacaktır.

## 9. Test stratejisi

Testler kontrollü tick, sabit olay girdileri, sahte saat ve deterministik test sistemleri kullanır. Gerçek sleep, sistem saati, render FPS veya platform zamanlayıcısı kullanılmaz.

En az şu senaryolar doğrulanmalıdır:
- Saniye/dakika/saat sürelerinin 60 Hz tick karşılıkları; sıfır/geçersiz süre ve hedef tick taşması.
- İstek başlangıç tick'inin değişmesi ve eski isteğin reddi.
- Olay yokken hedefe ulaşma; aralık ortasında olay; farklı tick'lerde olaylar; aynı tick'te çoklu olay.
- Handler'ın geleceğe olay eklemesi; Due-events/Post-simulation events faz politikası; geçmiş tick'e planlama reddi.
- Olayların EventOrderKey sırasıyla ve yalnızca bir kez işlenmesi.
- Kritik olmayan olayın işlenip atlamanın sürmesi.
- Kritik olayın kendi tick'inde işlenip commit edilmesi ve ardından atlamanın kesilmesi.
- Aynı tick'te kritik ve kritik olmayan olaylar; bağlama göre değişen kritiklik.
- Normal tick yürütmesi ile zaman atlamasının son WorldTick, scheduler snapshot, sistem izi, RNG ve durum hash'i bakımından eşitliği.
- Toplu ilerlemeyi desteklemeyen sistemde tick tick fallback; destekleyen sistemde referans yürütmeyle eşdeğer sonuç.
- Aralık içinde olay üretme veya olay sınırı bildirme sözleşmesi.
- Güvenli sınırda iptal ve iptal öncesi commit edilmiş ilerlemenin korunması.
- Faz hatasında scheduler rollback; commit hatasında fail-stop ve otomatik retry olmaması.
- Son başarılı tick'in doğru raporlanması ve denetleyicinin WorldClock'u doğrudan değiştirememesi.
- İki World Instance'ın bağımsız zaman atlaması ve birbirinin olaylarından etkilenmemesi.

## 10. Dokümantasyon ve CI

Gerekli belgeler en az şu konuları açıklamalıdır: istek/sonuç veri sözleşmesi; TimeSkipController/SimulationRuntime sınırı; olay segmentleme algoritması; kritik olay sınıflandırması; toplu ilerleme eşdeğerliği ve fallback; iptal/kısmi ilerleme/rollback/fail-stop; normal yürütme eşdeğerlik testleri; Aşama 7/8 kapsam sınırları.

Zorunlu CI matrisi:
- Ubuntu Linux — Debug
- Ubuntu Linux — Release
- Windows MSYS2 UCRT64 — Debug
- Windows MSYS2 UCRT64 — Release

Dört yapılandırmada CMake configure, build, CTest ve mevcut kalite kontrolleri başarılı olmalıdır. Önceki aşamaların testleri korunmalı ve çalıştırılmalıdır.

## 11. Aşama 6 kabul ölçütleri

Aşama 6 ancak aşağıdakilerin tamamı sağlandığında teknik olarak tamamlanmış sayılır:
1. Zaman atlama isteği ve sonuç veri sözleşmeleri uygulanmıştır.
2. Hedef tick hesabı 60 Hz ölçeğine uygun ve taşma güvenlidir.
3. Zaman atlaması yalnızca SimulationRuntime üzerinden yürütülür; WorldClock'a doğrudan hedef tick yazılmaz.
4. Zaman aralığı bekleyen olay sınırlarına göre segmentlenir.
5. SimulationPipeline fazları ve SimulationScheduler sıralama/yaşam döngüsü sözleşmeleri korunur.
6. Kritik olmayan olaylar işlenir ve tek başına atlamayı kesmez.
7. Kritik olay kendi tick'inde işlenip commit edildikten sonra atlama kesilir.
8. Aynı tick olaylarında deterministik sıra ve commit bütünlüğü korunur.
9. Normal tick yürütmesiyle aynı girdilerde aynı gözlemlenebilir sonuç üretilir.
10. Toplu ilerleme yalnızca eşdeğerliği kanıtlanan sistemlerde kullanılır; diğerlerinde güvenli fallback vardır.
11. İptal, kısmi ilerleme, faz hatası, commit hatası ve fail-stop sonuçları ayrılmıştır.
12. Denetleyici WorldClock, Scheduler veya pipeline iç durumunu yetkisiz değiştiremez.
13. Birden fazla World Instance bağımsız çalışır.
14. Otomatik ve önceki aşamaların regresyon testleri başarılıdır.
15. Dokümantasyon tamamlanmıştır.
16. Ubuntu Debug/Release ve Windows MSYS2 UCRT64 Debug/Release CI kapıları başarılıdır.
17. Çalışma yalnızca feature/world-time-core dalında commit edilmiş ve uzak dala gönderilmiştir.
18. Teknik kabul kaydı commit, test/CI kanıtı, kapsam dışı maddeler ve açık sorunları içerir.
19. Bağımsız denetim sonucu ayrı kaydedilir; yapılmadıysa yapılmış gibi sunulmaz.

**Çıkış kapısı:** Normal simülasyon ve zaman atlaması aynı olay/sistem kurallarıyla aynı başlangıç ve girdilerde aynı sonucu üretir. Zaman atlaması yalnızca hedefe ulaştığında veya açıkça kritik olayla karşılaştığında durur. Tüm kabul ölçütleri tamamlanmadan Aşama 7 başlatılamaz.

## 12. Geliştirme başlangıç kontrol listesi

- [ ] Aktif dalın `feature/world-time-core` olduğu doğrulanır.
- [ ] Uzak dal HEAD'i ve çalışma ağacının durumu raporlanır.
- [ ] `main` dalına geçilmez ve `main` üzerinde değişiklik yapılmaz.
- [ ] Aşama 5 kapanış commit'leri ve sonradan eklenmiş bütün değişiklikler korunur.
- [ ] Aşama 4 scheduler ve pipeline entegrasyonu yeniden incelenir.
- [ ] Mevcut testler ve CI tabanı doğrulanır.
- [ ] Tasarımın ADR-0005/ADR-0006 ile çelişmediği gösterilir.
- [ ] Uygulama, test, dokümantasyon ve CI tek bütünlüklü Aşama 6 çalışması olarak yürütülür.

Bu belge yalnızca Aşama 6 planıdır; uygulama, kod değişikliği veya Aşama 6'nın başlatıldığı anlamına gelmez.