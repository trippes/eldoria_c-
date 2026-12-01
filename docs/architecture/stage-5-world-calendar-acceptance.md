# Aşama 5 — Dünya Takvimi Uygulama ve Kabul Kaydı

## 1. Sürümlü takvim verisi

Standart takvim şablonu kaynak kodundaki sabit isim dizilerinden yüklenmez. Tek doğruluk kaynağı:

`content/calendars/eldoria.standard.v1.calendar`

Dosya, `ELDORIA_CALENDAR` başlık kaydıyla format sürümünü, takvim kimliğini, takvim sürümünü ve 60/60/60/24 zaman oranlarını taşır. Format sürümü 2'de dört `SEASON` kaydı; kararlı mevsim kimliğini, veri içindeki kullanıcıya dönük gösterim etiketini ve ay aralığını birlikte taşır. Tek `DAY_NAMES` kaydı ortak 30 günlük ad döngüsünü, on iki `MONTH` kaydı ise sıralı ay adlarını taşır. Böylece mevsim gösterim adları da C++ koduna gömülmeden takvim varlığından yüklenir. `load_world_calendar_definition(std::istream&)` dosyayı doğrulayarak `WorldCalendarDefinition` üretir. Bilinmeyen kayıtlar, eksik alanlar, yinelenen başlıklar, eksik ay/mevsim kayıtları ve geçersiz sayısal alanlar açık hata verir.

Takvim tanımı kimlik ve sürüm taşır. Standart Eldoria verisi 12 ay × 30 gün = 360 gün kuralını, dört adet 90 günlük mevsimi ve değişmez ay/gün sözlüğünü uygular. 30 gün adı takvim tanımında tek bir ortak sıralı döngü olarak saklanır; her ay bu döngüyü kullanır. Böylece sözlük 12 kez tekrarlanmaz ve doğrulama 30 adın boş/tekrarlı olmamasını zorunlu kılar.

## 2. World Definition ve World Instance sahipliği

- `WorldDefinition` takvim şablonunu sahiplenir. Takvim tanımı oluşturulurken doğrulanır ve salt okunur erişim sunar. Copy/move assignment işlemleri silinmiştir; mutable alias üzerinden mevcut bir tanımın sonradan atanarak değiştirilmesi engellenir.
- `WorldInstance` paylaşılan `std::shared_ptr<const WorldDefinition>` referansını, kendi `WorldClock` örneğini ve kendi `WorldCalendarEpoch` değerini sahiplenir. Instance kopyalanamaz/taşınamaz; böylece aynı instance kimliğine ait saat otoritesi kazara çoğaltılamaz. Salt okunur `WorldCalendar` projeksiyonu instance başına bir kez oluşturulur.
- Yeni World Instance için `WorldTick = 0` başlangıç tick'idir. Yeni instance epoch'u sıfır dışı başlangıç tick'iyle oluşturulamaz.
- Aynı WorldDefinition birden fazla instance tarafından paylaşılabilir; başlangıç epoch'ları ve WorldClock örnekleri birbirinden bağımsızdır.
- `WorldInstance::calendar()` salt okunur tarih projeksiyonu oluşturur. `WorldClock` ilerletme yetkisi yine yalnızca `SimulationRuntime` üzerindedir.

Bu iki model bu aşamada yalnızca zaman/takvim sahipliğini ifade eden minimal modellerdir; genel dünya içeriği, bölge, varlık veya persistence modeli değildir.

## 3. Tick'ten takvime dönüşüm

Bir saniye 60 tick, dakika 3.600 tick, saat 216.000 tick ve gün 5.184.000 tick'tir. Yıl 360 gündür; her ay 30 gün, her mevsim 90 gündür. Kullanıcıya sunulan yıl, ay ve gün indeksleri 1 tabanlıdır.

`WorldCalendar` tanımın doğrulanmış değer kopyasını ve instance epoch'unu saklar. `date_at(tick)` önce `try_subtract` ile epoch farkını güvenli hesaplar; ardından tamsayı bölme/kalan işlemleriyle gün, yıl, ay, mevsim ve gün içi saati üretir. Kayan nokta, sistem saati, bekleme veya bağımsız sayaç kullanılmaz. Sonuçtaki ay/gün/mevsim etiketleri sahipli `std::string` değerleridir; mevsim gösterim etiketi doğrudan doğrulanmış takvim verisinden alınır ve takvim nesnesinin ömrüne bağlı dangling view oluşmaz.

Epoch öncesi tick, geçersiz tanım/epoch ve temsil edilemeyen yıl açık exception ile raporlanır. Tick/year aritmetiği sessiz sarma yapmaz.

## 4. Prosedürel başlangıç tarihi

`make_procedural_calendar_epoch`, dünya seed'i, kararlı instance anahtarı, yıl aralığı ve başlangıç tick girdilerinden deterministik epoch üretir. Aynı girdiler aynı epoch'u verir. Yeni World Instance oluşturulurken epoch'un başlangıç tick'i 0 olmalıdır. Başlangıç tarihi WorldDefinition'a değil, WorldInstance'a aittir.

## 5. Mimari sınırlar

`WorldClock` instance başına tek dünya zamanı otoritesidir. `SimulationRuntime` tek ilerletme yetkilisidir. `WorldCalendar` ve `WorldInstance::calendar()` saati ilerletmez veya değiştirmez. Takvim yalnızca mevcut tick'i yorumlar. SDL3/grafik bağımlılığı yoktur. Save/load ve migration Aşama 8 kapsamındadır.

## 6. Otomatik test kapsamı

Catch2/CTest testleri:
- 12 ay ve 30 gün adının tam sırası; her ayda aynı gün adı döngüsü,
- 360 günlük yıl, 90 günlük mevsimler ve bütün ay/mevsim/yıl sınırları,
- tick 0, bir tick, gün içi saat sınırları, gün/ay/mevsim/yıl ve çok yıllı ilerleme,
- farklı başlangıç tarihleriyle bağımsız World Instance'lar,
- aynı girdilerle deterministik prosedürel epoch,
- hatalı/eksik takvim veri kayıtları, mevsim gösterim etiketlerinin varlığı/benzersizliği ve mevsim sınırlarındaki doğru etiketler, geçersiz epoch ve yıl/tick sınırları,
- WorldClock'un takvim sorgusu nedeniyle değişmemesi.

Testler gerçek sleep veya sistem saati kullanmaz; kontrollü tick ve sabit takvim asset'i kullanır.

## 7. CI ve teknik kabul kaydı

Zorunlu CI matrisi Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug ve Windows MSYS2 UCRT64 Release yapılandırmalarından oluşur. Her yapılandırmada CMake configure, build ve CTest başarılı olmalıdır.

### Son doğrulama

- Çalışma dalı: `feature/world-time-core`
- Uygulama ve mimari doğrulama commit'i: `54225f3fcbcf000e354856d564f9cfb080c4d25a`
- GitHub Actions: [CI run #46644631699](https://github.com/trippes/eldoria_c-/actions/runs/46644631699)
- Ubuntu Debug: başarılı — 98/98 CTest
- Ubuntu Release: başarılı — 98/98 CTest
- Windows MSYS2 UCRT64 Debug: başarılı — 98/98 CTest
- Windows MSYS2 UCRT64 Release: başarılı — 98/98 CTest
- Dört yapılandırmada CMake configure, build ve CTest adımları başarılıdır.

### Bağımsız denetim durumu

Bağımsız bir insan/ayrı ajan kod denetimi bu çalışma oturumunda gerçekleştirilemedi. Uygulama sonrası ikinci teknik inceleme yapıldı; ancak bu inceleme bağımsız denetim olarak sunulmamaktadır. Bağımsız denetim maddesi açık kalır.

### Bilinen kapsam sınırları

- `WorldDefinition` ve `WorldInstance` bu aşamada yalnızca takvim ve zaman sahipliğini temsil eden minimal modellerdir; genel dünya içeriği modeli değildir.
- Takvim asset'inin dosya yolu/akışının uygulama başlangıcında çözülmesi çağıran katmanın sorumluluğundadır.
- Save/load, migration ve takvim sürümüyle persistence entegrasyonu Aşama 8 kapsamındadır.

### Teknik kabul sonucu

Takvim veri modeli, sabit sözlük, epoch sahipliği, deterministik dönüşüm, taşma/sınır güvenliği, otomatik testler, dokümantasyon ve dört zorunlu CI kapısı başarıyla tamamlanmıştır. Bağımsız denetim yapılmadığı açıkça kaydedilmiştir. Bu kayıt Aşama 5'in teknik uygulama kabulünü gösterir; Aşama 6'ya geçiş için ayrıca kullanıcı kararı gerekir.

## 8. Son teknik inceleme kaydı

- İnceleme tarihi: 2026-12-01
- İncelenen dal: `feature/world-time-core`
- İncelenen HEAD: `77e7aaddee7176b32913caefe132bc24b7198aa5`
- Kapsam: Aşama 5 planı, ADR-0006, takvim tanımı ve parser, epoch/tick dönüşümü, WorldDefinition/WorldInstance sahipliği, WorldClock/SimulationRuntime sınırı, otomatik testler ve önceki bulguların düzeltmeleri.
- Sonuç: İncelenen uygulamada yeni bir engelleyici hesaplama, sahiplik veya mimari ihlal tespit edilmedi. Önceki iki bulgunun (WorldDefinition assignment değişmezliği ve mevsim etiketlerinin veriye taşınması) düzeltildiği doğrulandı.
- C++ unsigned aritmetik ve sıfıra bölme davranışı, C++ Reference (cppreference) belgeleriyle karşılaştırıldı.
- Son CI: [GitHub Actions run #46653330811](https://github.com/trippes/eldoria_c-/actions/runs/46653330811)
  - Ubuntu Debug: başarılı — 98/98 CTest
  - Ubuntu Release: başarılı — 98/98 CTest
  - Windows MSYS2 UCRT64 Debug: başarılı — 98/98 CTest
  - Windows MSYS2 UCRT64 Release: başarılı — 98/98 CTest
- Teknik inceleme sonucu: engelleyici bulgu yok.
- Bağımsız denetim durumu: Ayrı bir insan/ajan tarafından bağımsız kod denetimi gerçekleştirilmedi. Bu inceleme uygulama sonrası teknik incelemedir ve bağımsız denetim yerine geçmez.
- Bu kayıt yalnızca teknik inceleme ve doğrulama kanıtını günceller; Aşama 5'in resmî kapanış kararı ve Aşama 6'ya geçiş kullanıcı onayına bağlıdır.
