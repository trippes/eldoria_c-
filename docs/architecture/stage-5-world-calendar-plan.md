# Aşama 5 — Dünya Takvimi Geliştirme Planı

- Durum: Plan
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Hedef dal: `feature/world-time-core`
- Ön koşullar: Aşama 1–4 teknik kabulü
- Dayanaklar:
  - [Dünya Zamanı Çekirdeği — Teknik Tasarım](world-time-core-design.md)
  - [Eldoria Genel Mimari Belgesi](eldoria-architecture.md)
  - [ADR-0005 — Dünya Zamanı ve Aksiyon Süreleri](../decisions/ADR-0005-world-time-and-action-time.md)
  - [ADR-0006 — Geliştirme Aşamaları Yönetimi ve Dünya Zamanı Değişmezleri](../decisions/ADR-0006-development-stage-governance-and-core-invariants.md)

## 1. Amaç

Aşama 5'in amacı, Eldoria'nın sabit takvim şablonunu ve World Instance başlangıç tarihini kullanarak `WorldTick` değerini deterministik biçimde takvim tarihine dönüştüren `WorldCalendar` altyapısını oluşturmaktır.

Bu aşama yeni bir zaman yürütme mekanizması oluşturmaz. `WorldClock` tek zaman otoritesi olmaya devam eder; dünya zamanını yalnızca `SimulationRuntime` ilerletir. Takvim yalnızca mevcut tick değerini yorumlar ve tarih bileşenlerini üretir.

Çalışma tek ve bütünlüklü bir geliştirme aşaması olarak yürütülecektir. Alt aşamalara bölünmeyecek ve kabul ölçütleri tamamlanmadan Aşama 6'ya geçilmeyecektir.

## 2. Kabul edilmiş takvim kuralları

Eldoria'nın standart takvim modeli aşağıdaki sabit kurallara dayanır:

1. Bir yıl tam olarak **360 gün** sürer.
2. Bir yılda **12 ay** bulunur.
3. Her ay tam olarak **30 gün** sürer.
4. Artık yıl, artık gün veya yıl uzunluğunu değiştiren istisna mekanizması bulunmaz.
5. Her ayın kendine ait, takvim verisinde tanımlanan özel bir adı bulunur.
6. Ay içindeki 30 günün her birinin kendine ait özel bir adı bulunur.
7. Yıl numarası sayısaldır ve yıllar sırayla ilerler.
8. Gün adları haftanın günleri değildir. Haftalık döngü bu aşamada tanımlanmayacaktır.
9. Ay ve gün adları kod içine sabitlenmeyecek; takvim tanımının verisi olarak taşınacaktır.
10. NPC diyalogları ve diğer oyun sistemleri tarih bileşenlerini kullanarak doğal tarih ifadeleri üretebilmelidir.
11. Ay ve gün adları bütün oturumlarda sabittir; prosedürel dünya başlangıcı bu adları değiştiremez.
12. Mevsimler sabit sırayla ve üçer aylık gruplar hâlinde belirlenir: 1–3. aylar İlkbahar, 4–6. aylar Yaz, 7–9. aylar Sonbahar, 10–12. aylar Kış.
13. Yılın ilk günü İlkbaharın ilk günü; yılın 360. ve son günü Kışın son günüdür. Her mevsim 90 gün sürer.

Örnek tarih ifadesi:

> En son seni 5. Yılın Bereket Ayı'nın Dolunay Günü'nde görmüştüm.

“Bereket Ayı” ve “Dolunay Günü” önceki konuşmada verilen örneklerdir; nihai özel adlar aşağıdaki Eldoria takvim sözlüğüyle belirlenmiştir. Bu adlar kurmaca Eldoria dilinin ilk standart kelime kümesidir. Adlar mevcut bir dilden alıntı olarak tasarlanmamıştır; bütün dünya dillerinde tesadüfi benzerlik bulunmadığı iddiası ise doğrulanmış kabul edilmez.

### 2.1. On iki ay adı

Ay adları yıl içindeki sıralarıyla şöyledir:

| Sıra | Ay adı | Mevsim |
|---:|---|---|
| 1 | Averun | İlkbahar |
| 2 | Zelvaya | İlkbahar |
| 3 | Noryeth | İlkbahar |
| 4 | Kavira | Yaz |
| 5 | Thalune | Yaz |
| 6 | Merovai | Yaz |
| 7 | Seyraka | Sonbahar |
| 8 | Vunelith | Sonbahar |
| 9 | Orzena | Sonbahar |
| 10 | Lyravon | Kış |
| 11 | Demeru | Kış |
| 12 | Qaselya | Kış |

### 2.2. Otuz gün adı

Her ayda aynı sırayla kullanılan 30 gün adı şöyledir:

| Gün | Özel ad | Gün | Özel ad | Gün | Özel ad |
|---:|---|---:|---|---:|---|
| 1 | Aruven | 11 | Koryn | 21 | Uvelis |
| 2 | Belthir | 12 | Lethai | 22 | Voryn |
| 3 | Cazora | 13 | Mavora | 23 | Welyra |
| 4 | Delyth | 14 | Neyrin | 24 | Xevora |
| 5 | Evrani | 15 | Othava | 25 | Ythalen |
| 6 | Feylor | 16 | Peryth | 26 | Zoravi |
| 7 | Gaveth | 17 | Qelun | 27 | Alyndor |
| 8 | Hyruna | 18 | Raveth | 28 | Brevai |
| 9 | Izelor | 19 | Sylora | 29 | Ceryn |
| 10 | Javeth | 20 | Tavrin | 30 | Doveth |

### 2.3. Adlandırma ve kullanım kuralları

- Ay ve gün adları takvim şablonunun sabit verisidir; oturum başlangıcına veya prosedürel dünya üretimine göre değiştirilemez.
- Gün adları haftanın günleri değildir. Her ayın 1–30 arasındaki tarih sırasını adlandırır; aynı 30 ad her ay yeniden kullanılır.
- Yazım biçimi, büyük/küçük harf standardı ve telaffuz sözleşmesi oyun verisi ve yerelleştirme katmanında tutarlı uygulanmalıdır.
- Bu 42 ad, Eldoria kurmaca dilinin başlangıç sözlüğüdür. Gelecekte bu dil genişletilirken mevcut adlar geriye dönük olarak değiştirilmemelidir.
- Tarih ifadesi örneği: “En son seni 5. Yılın Thalune Ayı'nın Othava Günü'nde görmüştüm.”

### 2.4. Eldoria kurmaca dili için dilsel temel

Bu takvimde kullanılan 12 ay adı ve 30 gün adı, Eldoria'ya özgü kurmaca dilin ilk standart kelime kümesini oluşturur. Bu adlandırma sistemi yalnızca takvim etiketleri olarak görülmemeli; ileride geliştirilecek dilin ses ve yazım geleneğinin başlangıç noktası olarak korunmalıdır.

Şimdilik belirlenen dilsel ilkeler bir tam gramer değil, başlangıç düzeyinde ses-biçim tasarım kurallarıdır:

- Kelimeler, bu sözlükte görülen ünlü-ünsüz dengesi ve hece akışıyla uyumlu biçimde türetilmelidir.
- Yazımda tutarlı harf-ses ilişkisi hedeflenmelidir; telaffuz ve vurgu kuralları dil tasarımının ileriki çalışmasında açıkça tanımlanacaktır.
- Yeni kelimeler mevcut 42 adla ses ve biçim bakımından uyumlu olmalı; rastgele harf dizileri olarak üretilmemelidir.
- Mevcut ay ve gün adları temel sözlük öğeleridir; ileride gramer geliştirilirken geriye dönük olarak değiştirilmemelidir.
- Henüz çoğul yapısı, isim hâlleri, iyelik, zaman/kip, fiil çekimi, sözdizimi veya türetme ekleri kararlaştırılmış değildir. Bunlar ileride ayrı ve tutarlı bir dil tasarımı çalışmasında belirlenecektir.

Gelecekte bu dil; kutsal metinler, dualar, ilahiler, kehanetler, kadim yazıtlar, hanedan ve kişi adları, coğrafi adlar, unvanlar ve kültürel terimler için ortak dilsel temel olacaktır. Bu tür içerikler oluşturulurken aynı ses-yazım kuralları ve daha sonra kararlaştırılacak gramer kullanılmalıdır. Eldoria dili için üretilecek her yeni özel ad, bu dilin söz varlığına aitmiş gibi tutarlı biçimde tasarlanmalıdır.

Bu bölüm, dilin tam gramerini veya kutsal metinlerin içeriğini Aşama 5 kapsamına almaz; yalnızca takvim adlarının gelecekteki dil tasarımında korunacak başlangıç sözlüğü olduğunu kayda geçirir.

## 3. Zaman çözünürlüğü ve tarih hesabı

ADR-0005 ve mevcut zaman çekirdeğiyle uyumlu standart zaman ölçeği korunur:

| Birim | Değer |
|---|---:|
| Tick / oyun içi saniye | 60 tick |
| Dakika | 60 saniye |
| Saat | 60 dakika |
| Gün | 24 saat |
| Ay | 30 gün |
| Yıl | 12 ay = 360 gün |

Buna göre standart takvimde:

- 1 gün = 86.400 oyun içi saniye = 5.184.000 tick
- 1 ay = 30 gün
- 1 yıl = 360 gün = 31.104.000 oyun içi saniye = 1.866.240.000 tick

Bu değerler takvim dönüşümünde tamsayı aritmetiğiyle ve taşma denetimiyle hesaplanacaktır. Kayan nokta, işletim sistemi saati, gerçek zaman beklemesi veya render FPS'si tarih hesabına katılmayacaktır.

## 4. Takvim veri modeli

Aşama kapsamında sürümlenmiş ve doğrulanabilir bir `WorldCalendarDefinition` sözleşmesi oluşturulacaktır. Tanım en az şu bilgileri taşımalıdır:

- Takvim kimliği ve sürümü.
- Tick/saniye, saniye/dakika, dakika/saat ve saat/gün oranları.
- Yıldaki ayların sıralı listesi ve her ayın adı.
- Her ayın gün sayısı.
- Ay içindeki günlerin sıralı ad listesi.
- Yılın ay sayısı ve toplam gün sayısı gibi doğrulanabilir türetilmiş değerler.
- Mevsimlerin ay aralıkları ve adları (İlkbahar, Yaz, Sonbahar, Kış).
- Takvim şablonundan ayrı olarak World Instance için belirlenen başlangıç takvim tarihi (yıl, ay, gün ve gün içi saat bileşenleri) ile bu tarihin bağlandığı başlangıç tick'i.

Standart Eldoria takvimi bu belgede tanımlanan 12 sabit ay adını ve 30 sabit gün adını kullanacaktır. Bu adlar oturumlar arasında değişmez ve prosedürel olarak üretilmez. Takvim kimliği ve sürümü bu sabit şablonun hangi sürümünün kullanıldığını belirler; farklı World Instance'lar aynı adlandırma ve mevsim şablonunu paylaşır.

Tanım, oluşturulduktan sonra takvim hesaplaması boyunca değişmez kabul edilmelidir. Çalışma anında tanımı sessizce değiştirmek, aynı tick'in farklı tarihler üretmesine yol açmamalıdır.

## 5. WorldCalendar dönüşüm modeli

`WorldCalendar`, kendisine verilen `WorldTick` değerini aşağıdaki tarih bileşenlerine dönüştürecektir:

- Sayısal yıl.
- Ay indeksi ve ay adı.
- Ay içi gün indeksi ve gün adı.
- Saat, dakika ve saniye.
- Gerekli görülen toplam yıl/gün gibi salt okunur türetilmiş alanlar.

Dönüşüm deterministik, salt okunur ve yan etkisiz olmalıdır. Takvim:

- `WorldClock` değerini değiştiremez.
- `SimulationRuntime` veya `SimulationScheduler` davranışını değiştiremez.
- Kendi tick sayacını veya bağımsız zaman otoritesini oluşturamaz.
- NPC, görev, ekonomi veya dünya simülasyonu kuralı yürütmez.

Tarih bileşenlerinin indeksleme sözleşmesi açık olmalıdır. Kullanıcıya ve oyun içeriğine sunulan yıl, ay ve gün numaraları 1 tabanlı olmalıdır; iç uygulama indeksleri farklıysa dönüşüm sınırı bunu açıkça yönetmelidir.

## 6. Prosedürel başlangıç tarihi ve tick referansı

Takvim şablonu sabittir; ancak yeni bir World Instance/oturumun başlayacağı takvim tarihi prosedürel olarak belirlenebilir. Örneğin bir oturum 2500. yılın Kış mevsiminde, başka bir oturum 1500. yılın Yaz mevsiminde başlayabilir. Başlangıç tarihi yıl, ay, gün ve gerekiyorsa gün içi saat bileşenleriyle açıkça temsil edilir.

Her World Instance kendi başlangıç takvim tarihine ve bu tarihe karşılık gelen başlangıç tick referansına sahip olur. Varsayılan ve önerilen sözleşme, yeni instance için `WorldTick = 0` değerinin o instance'ın prosedürel başlangıç tarihini göstermesidir. `WorldCalendar`, mevcut tick ile başlangıç tick'i arasındaki farkı başlangıç tarihine ekleyerek tarihi hesaplar. Böylece tick 0'ın evrensel olarak 1. yılın 1. günü olması gerekmez.

Başlangıç tarihi World Definition'ın sabit takvim şablonuna değil, World Instance/Session başlangıç durumuna aittir. Aynı World Definition'dan oluşturulan iki bağımsız oturum farklı başlangıç tarihleri alabilir; ay adları, gün adları ve mevsim eşlemesi ise değişmez. Başlangıç tarihi üretimi deterministik dünya/oturum oluşturma girdilerinden yapılmalı ve oluşturulan tarih açıkça saklanabilir bir veri alanı olarak sunulmalıdır.

Bu modelde epoch, her instance için başlangıç tick'i ile başlangıç takvim tarihi arasındaki eşlemedir. Takvim dönüşümü bu eşlemeyi salt okunur kullanır; `WorldClock` değerini değiştirmez.

## 7. World Definition ve World Instance sahipliği

- Sabit takvim şablonu (kimlik, sürüm, 12 ay adı, 30 gün adı ve mevsim eşlemesi) World Definition / World Foundation kapsamına aittir.
- Prosedürel başlangıç takvim tarihi ve başlangıç tick referansı World Instance / Session kapsamına aittir.
- World Instance, kullandığı World Definition'ın takvim şablonunu ve kendi başlangıç tarihini kullanarak tarih hesaplar.
- Aynı World Definition'ı kullanan birden fazla World Instance aynı takvim şablonunu paylaşabilir; ancak her instance farklı prosedürel başlangıç tarihi ve kendi `WorldClock` değeriyle bağımsız tarih üretir.
- Farklı World Instance'lar aynı WorldTick değerini farklı başlangıç tarihleri nedeniyle farklı takvim tarihlerine dönüştürebilir.
- Takvim, World Instance'ın saatini sahiplenmez veya ilerletmez.
- Bu aşamada save/load uygulaması yapılmaz. Persistence entegrasyonu Aşama 8 kapsamındadır; burada yalnızca ileride takvim kimliği/sürümü ve epoch referansının saklanabilmesine uygun açık veri sözleşmesi tanımlanır.

## 8. Doğrulama ve hata güvenliği

Takvim tanımı oluşturulurken en az şu koşullar doğrulanmalıdır:

- Kimlik ve sürüm geçerli olmalıdır.
- Ay sayısı tam olarak 12 olmalıdır.
- Her ay tam olarak 30 gün içermelidir.
- Her ay adı boş olmamalı ve aynı takvim içinde benzersiz olmalıdır.
- Her ayın 30 gün adı bulunmalıdır.
- Gün adları boş olmamalı ve gün adları listesinde benzersiz olmalıdır.
- Zaman birimi oranları sıfır olamaz ve hesaplanabilir olmalıdır.
- World Instance başlangıç tarihi geçerli, takvim aralıklarına uygun ve temsil edilebilir olmalıdır.
- Başlangıç tick referansı geçerli olmalı; tick farkı hesabı taşma güvenli yapılmalıdır.
- Mevsim eşlemesi dört mevsimi kapsamalı, çakışmasız ve boşluksuz biçimde 12 ayı üçer aylık gruplara ayırmalıdır.
- Türetilmiş gün/yıl/tick hesaplarında tamsayı taşması oluşmamalıdır.

Geçersiz tanım sessizce düzeltilmemeli veya varsayılan değerlerle örtülmemelidir; açık doğrulama hatası döndürmelidir.

## 9. Test kapsamı

Testler gerçek `sleep` veya sistem saatine dayanmayacaktır. Kontrollü `WorldTick` değerleriyle aşağıdakiler doğrulanacaktır:

- World Instance başlangıç tick'i ve prosedürel başlangıç tarihi eşlemesi.
- Farklı başlangıç yılları, ayları ve mevsimlerinden başlayan oturumlar.
- Başlangıç tarihinden ileri tick dönüşümü ve yıl sonundan yeni yılın ilk gününe geçiş.
- Mevsim sınırları: 1., 4., 7. ve 10. ayların ilk günü ile 3., 6., 9. ve 12. ayların son günü.
- Saniye, dakika, saat ve gün sınırları.
- 30. günün son anı ile sonraki ayın ilk anı.
- 12. ayın son anı ile sonraki yılın ilk anı.
- Birkaç yıl sonrasına doğru dönüşüm.
- 360 günlük yıl döngüsünün kesintisiz tekrarı.
- Ay ve gün adlarının doğru indekslerden alınması.
- Aynı takvim şablonunu kullanan bağımsız World Instance'ların farklı başlangıç tarihleriyle aynı tick için farklı tarihler üretebilmesi.
- Aynı girdilerin tekrarlı çalıştırmalarda aynı sonucu vermesi.
- Geçersiz tanımların reddedilmesi.
- En büyük tick ve aritmetik sınırlarında taşma güvenliği.
- Instance başlangıç tarihi, başlangıç tick'i ve takvim şablonu sürümü semantiğinin açıkça korunması.

## 10. Dokümantasyon ve CI

Aşama kapsamında:

- Takvim veri modeli ve dönüşüm sözleşmesi belgelenir.
- World Definition / World Instance sahiplik sınırı belgelenir.
- Bu belgede kesinleştirilen 12 ay ve 30 gün adı sürümlü takvim verisine eklenir.
- Gerekli mimari belge ve karar kayıtları güncellenir.
- Ubuntu Linux ve Windows MSYS2 UCRT64 Debug/Release CI yapılandırmalarının tamamında derleme ve testler başarılı olmalıdır.

## 11. Aşama dışı kapsam

Aşağıdakiler Aşama 5'te uygulanmayacaktır:

- Olay tabanlı zaman atlaması.
- Aksiyon ve faaliyet süreleri.
- Save/load uygulaması ve migration.
- Takvim veya saat kullanıcı arayüzü.
- NPC diyalog sisteminin kendisi; yalnızca tarih verisini tüketebilecek sözleşme sağlanır.
- Mevsim etkileri, hava durumu, tarım veya ekonomi kuralları (mevsim tarihinin hesaplanması bu aşamaya dahildir).
- Haftanın günleri veya haftalık döngü.
- Artık yıl/artık gün veya değişken yıl uzunluğu.

## 12. Aşama 5 kabul ölçütleri

Aşama 5 ancak aşağıdaki koşulların tamamı karşılandığında teknik olarak tamamlanmış sayılır:

1. World Definition tabanlı, kimlikli ve sürümlü takvim tanımı uygulanmış olmalıdır.
2. 12 ay × 30 gün = 360 gün kuralı doğrulamayla güvence altına alınmalıdır.
3. Averun, Zelvaya, Noryeth, Kavira, Thalune, Merovai, Seyraka, Vunelith, Orzena, Lyravon, Demeru ve Qaselya ay adları ile belgelenen 30 gün adı sürümlü takvim verisinde bulunmalıdır; adlar kod içine gömülmemelidir.
4. Her World Instance için prosedürel başlangıç takvim tarihi ve başlangıç tick referansı uygulanmış ve belgelenmiş olmalıdır.
5. Sabit 12 ay adı, 30 gün adı ve dört mevsimin üçer aylık eşlemesi takvim verisinde tanımlanmış olmalıdır; yılın ilk günü İlkbaharın ilk günü, son günü Kışın son günü olmalıdır.
6. `WorldCalendar`, `WorldTick` değerini taşma güvenli ve deterministik biçimde tarih bileşenlerine dönüştürmelidir.
7. Takvim `WorldClock` değerini veya SimulationRuntime yürütmesini değiştirmemelidir.
8. Aynı takvim şablonunu kullanan birden fazla bağımsız World Instance kendi başlangıç tarihleriyle doğru çalışmalıdır.
9. Sınır, mevsim geçişi, geçersiz tanım, çok yıllı dönüşüm ve taşma testleri tamamlanmalıdır.
10. Dokümantasyon güncellenmiş olmalıdır.
11. Ubuntu Linux ve Windows MSYS2 UCRT64 Debug/Release CI kapılarının tamamı başarılı olmalıdır.
12. Teknik kabul kaydı; dalı, commit'i, test sonuçlarını, CI çalıştırmalarını, kapsam dışı maddeleri ve varsa açık denetim notlarını içermelidir.
13. Bağımsız denetim yapılmışsa sonucu ayrıca kaydedilmelidir; yapılmamışsa yapılmış gibi raporlanmamalıdır.

**Çıkış kapısı:** Birden fazla WorldCalendar tanımı aynı monoton WorldTick çekirdeğini kullanarak doğru ve bağımsız tarih dönüşümü yapar; her World Instance kendi WorldClock değerine göre doğru takvim tarihini elde eder. Bu koşul ve diğer tüm kabul ölçütleri tamamlanmadan Aşama 6 başlatılamaz.
