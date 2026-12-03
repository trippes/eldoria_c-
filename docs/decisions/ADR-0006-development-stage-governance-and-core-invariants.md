# ADR-0006: Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri

- Durum: Kabul edildi
- Tarih: 2026-12-01
- Depo: trippes/eldoria_c-
- Uygulama dalı: feature/world-time-core

> **Güncel uygulama durumu (2026-12-02):** Bu ADR'de sıralanan Dünya Zamanı Çekirdeği tarihsel ZÇ-01–ZÇ-08 tamamlanmış ve mevcut kapsamıyla kapatılmıştır. Aşama sırası ve kabul kapıları genel geliştirme yönetişimi kuralı olarak geçerlidir; aşağıdaki ZÇ-05 bölümü ise çekirdek geliştirilirken kullanılan tarihsel aşama kapsamı/kabul kapısı kaydıdır. Tamamlanma ve doğrulama kanıtları [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md) belgesinde tutulur.
- İlgili karar: [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](ADR-0005-world-time-and-action-time.md)
- İlgili teknik tasarım: [Dünya Zamanı Çekirdeği — Birleşik Mimari ve Tamamlanma Dosyası](../architecture/world-time-core-complete.md)

## 1. Amaç

Bu karar, Eldoria C++ dünya zamanı çekirdeğinin aşamalı geliştirme ve kabul disiplinini sabitler. Ayrıca bütün sonraki aşamaların uyması gereken temel teknik değişmezleri tek ve açık bir referans altında toplar.

Bu belge, ADR-0005 ve dünya zamanı teknik tasarımındaki kararları değiştirmez; onların geliştirme sürecinde uygulanma ve doğrulanma kurallarını bağlayıcı hale getirir.

## 2. Aşama yürütme ve kabul kuralı

> Bu ADR'deki 1–8 numaralı sıra, **Zaman Çekirdeği Tarihsel Aşamaları (ZÇ)**dır. Genel geliştirme yol haritasındaki aşamalar **GY** önekiyle adlandırılır; örneğin GY-05 makro coğrafyadır ve ZÇ-05 dünya takvimidir. Bu iki numaralandırma birbirinin yerine kullanılamaz.

1. Onaylanmış aşama sırası aynen korunur:
   - ZÇ-01 — Tick pipeline ve Runtime yürütme sözleşmesi
   - ZÇ-02 — Taşma ve zaman güvenliği
   - ZÇ-03 — Deterministik yürütme
   - ZÇ-04 — Zamanlanmış olay sistemi
   - ZÇ-05 — Dünya takvimi
   - ZÇ-06 — Olay tabanlı zaman atlaması
   - ZÇ-07 — Aksiyon zaman altyapısı
   - ZÇ-08 — Kayıt/yükleme entegrasyonu
2. Bir aşamanın tanımlı kapsamı ve kabul kriterlerinin tamamı karşılanmadan sonraki aşamaya başlanamaz.
3. Her aşama, kendi kapsamındaki işi tek ve bütünlüklü bir geliştirme çalışmasında tamamlamayı hedefler.
4. Aşamalar, kapsamı küçültüp erken kabul elde etmek amacıyla alt aşamalara bölünmez.
5. Bir aşama ancak uygulama, otomatik testler, gerekli dokümantasyon ve zorunlu CI kapıları tamamlandığında kabul edilebilir.
6. Başarısız veya eksik kabul kriterleri açıkça listelenir; sonraki aşamaya geçiş gerekçesi olarak kullanılamaz.
7. Bağımsız denetim yapılmadıysa yapılmış gibi raporlanamaz; teknik kabul ile bağımsız denetim birbirinden ayrı kaydedilir.

## 3. Değiştirilemez teknik kararlar

Aşağıdaki kararlar, yeni bir mimari karar kaydıyla açıkça değiştirilmedikçe bütün aşamalarda bağlayıcıdır:

### 3.1 Simülasyon hızı

- Simülasyon sabit 60 Hz hedef hızında çalışır.
- Bir tick, 1/60 oyun içi saniyeyi temsil eder.
- Render FPS'si simülasyon tick miktarını belirlemez.

### 3.2 Biriken tick politikası

- Biriken tam tick'ler carry politikasıyla korunur.
- Çalışma bütçesi dolduğunda işlenmemiş tick borcu silinmez veya atılmaz.
- Aritmetik sınır hataları açıkça bildirilir; sessiz sarma veya veri kaybı yasaktır.

### 3.3 Zaman atlamasının kesilmesi

- Zaman atlaması kesilme politikası critical'dır.
- Yalnızca açıkça kritik olarak sınıflandırılan olaylar zaman atlamasını keser.
- Kritik olmayan olaylar işlenir; tek başlarına zaman atlamasını durdurmaz.

### 3.4 Tek dünya zamanı otoritesi

- Her World Instance için tek otoriter dünya zamanı WorldClock tarafından tutulur.
- WorldClock monoton WorldTick değerini taşır; takvim gösterimi veya aksiyonlar ayrı bir global saat oluşturamaz.
- Dünya zamanının ilerletilmesi yalnızca SimulationRuntime yetkisindedir.
- SimulationRuntime, zamanı mevcut simülasyon yürütme/commit sözleşmesine uygun olarak ilerletir.
- Takvim, scheduler, aksiyonlar, zaman atlama denetleyicisi ve oyun sistemleri WorldClock değerini doğrudan değiştiremez.

### 3.5 Dil, standart ve platform

- Uygulama dili C++20'dir.
- Zaman çekirdeği SDL3'ten bağımsız kalır.
- SDL3, gerekirse yalnızca Platform/Infrastructure adaptörlerinde kullanılabilir; Core ve Simulation katmanlarına SDL3 bağımlılığı eklenemez.
- Windows ve Linux uyumluluğu korunur.
- Zorunlu derleme ve test doğrulaması Ubuntu Linux ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarını kapsar.

## 4. Uygulama ve değişiklik yönetimi

- Yeni bir aşama, bu belgedeki değişmezleri ve ADR-0005'i temel alır.
- Aşama kapsamı bu değişmezlerden biriyle çelişiyorsa uygulama başlamadan önce mimari çelişki çözülmeli ve gerekiyorsa yeni ADR kabul edilmelidir.
- Bir uygulama kolaylığı, mevcut mimari kararı sessizce değiştiremez.
- Testler mümkün olduğunca kontrollü tick, sahte saat ve deterministik girdiler kullanır; zaman birim testleri gerçek sleep'e dayanmaz.
- Aşama kabul kaydı; dalı, commit'i, test sonuçlarını, CI çalıştırmalarını, kapsam dışı maddeleri ve varsa açık denetim notlarını belirtir.
- Çalışmalar onaylanmış özellik dalında yürütülür; main dalı doğrudan geliştirme hedefi değildir.

## 5. ZÇ-05'e etkisi (TARİHSEL AŞAMA KAYDI — TAMAMLANDI)

ZÇ-05 — Dünya Takvimi, geliştirme sırasında bu kararların tamamına uygun olarak uygulanmış ve kabul edilmiştir. Aşağıdaki maddeler o aşamanın bağlayıcı tasarım/kabul koşullarını tarihsel kayıt olarak korur; ZÇ-05'in hâlen beklediği veya yeniden başlatılması gerektiği anlamına gelmez.

- WorldCalendar, WorldTick değerini takvim alanlarına dönüştürür; WorldClock'u ilerletmez.
- Takvim hesaplamaları C++20 zaman çekirdeğinde, SDL3'ten bağımsız ve deterministik olmalıdır.
- Takvim yapılandırması World Definition/World Instance sahiplik sınırlarını korumalıdır.
- Takvim dönüşümleri ve sınır davranışları Windows ve Linux üzerinde test edilmelidir.
- ZÇ-05'in kendi kabul kriterleri tamamen karşılanmadan ZÇ-06'ya geçilemez.

## 6. Öncelik

Bu belge geliştirme süreci ve burada listelenen değişmezler için bağlayıcıdır. Takvim kurallarının ayrıntıları, epoch, takvim alanları ve dönüşüm semantiği ZÇ-05 tasarımında belirlenir; bu ayrıntılar mevcut değişmezleri ihlal edemez.
