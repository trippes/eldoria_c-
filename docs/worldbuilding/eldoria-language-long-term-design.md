# Eldoria'ya Özgü Dil — Uzun Vadeli Tasarım Taslağı

- Durum: Uzun vadeli tasarım / uygulama dışı
- Tarih: 2026-12-01
- Depo: `trippes/eldoria_c-`
- Hedef dal: `feature/world-time-core`
- Öncelik: Oyun temelleri tamamlandıktan sonra ele alınacak
- İlişkili belge: [Aşama 5 — Dünya Takvimi Geliştirme Planı](../architecture/world-time-core-complete.md#3-kaynak-belge-docsarchitecturestage-5-world-calendar-planmd)

## 1. Amaç ve zamanlama

Eldoria evrenine ait, kendi ses düzeni, söz varlığı ve grameri bulunan özgün bir kurmaca dil oluşturulması uzun vadeli dünya inşası hedefidir. Bu çalışma mevcut oyun temellerinin, simülasyon çekirdeğinin veya öncelikli oynanış sistemlerinin önüne geçmeyecektir.

Dil tasarımı, oyunun temel mimarisi ve gerekli oynanış altyapısı yeterince olgunlaştıktan sonra ayrı bir dünya inşası çalışması olarak başlatılacaktır. Bu belge şimdilik yönü, kapsamı ve korunacak ilk kararları kaydeder; uygulama görevi veya yakın vadeli geliştirme aşaması değildir.

## 2. Mevcut başlangıç malzemesi

Dünya takvimi için oluşturulan aşağıdaki 42 özel ad, dilin ilk sözlük çekirdeği olarak korunacaktır:

- 12 ay adı: Averun, Zelvaya, Noryeth, Kavira, Thalune, Merovai, Seyraka, Vunelith, Orzena, Lyravon, Demeru, Qaselya.
- 30 gün adı: Aruven, Belthir, Cazora, Delyth, Evrani, Feylor, Gaveth, Hyruna, Izelor, Javeth, Koryn, Lethai, Mavora, Neyrin, Othava, Peryth, Qelun, Raveth, Sylora, Tavrin, Uvelis, Voryn, Welyra, Xevora, Ythalen, Zoravi, Alyndor, Brevai, Ceryn, Doveth.

Bu adlar Eldoria dilinin ilk standart kelime kümesi ve korunacak mevcut söz varlığıdır. İleride gramer geliştirilirken bu adlar geriye dönük olarak değiştirilmemelidir. Yeni kelimeler bu adlarla uyumlu ses ve yazım ilkelerine göre türetilmelidir.

Bu kelimelerin dünyadaki bütün doğal dillerden kesin olarak farklı olduğu iddia edilmez. Amaç, belirli bir gerçek dilden kelime kopyalamak değil, Eldoria evreni için tutarlı ve özgün bir dil sistemi tasarlamaktır.

## 3. Tasarım ilkeleri

1. **Tutarlılık:** Yeni kelimeler, kişi ve yer adları aynı ses, hece ve yazım sistemine uymalıdır.
2. **Özgünlük:** Dil, gerçek bir dilin doğrudan kopyası veya rastgele fantastik heceler yığını olmamalıdır.
3. **Genişletilebilirlik:** Söz varlığı ve gramer, yeni kavramları ifade edebilecek biçimde tasarlanmalıdır.
4. **Tarihsel derinlik:** Dilin farklı dönemleri, eski biçimleri, lehçeleri veya törensel kullanımları ileride ihtiyaç duyulursa tanımlanabilir.
5. **Anlam bütünlüğü:** Özel isimler yalnızca kulağa hoş gelen sesler olmamalı; dilin kökleri ve anlam oluşturma kurallarıyla açıklanabilmelidir.
6. **Kademeli geliştirme:** Tam gramer ve kapsamlı sözlük tek seferde uydurulmayacak; kararlar birbirine bağlı ve belgeli biçimde oluşturulacaktır.
7. **Oyun önceliği:** Dil tasarımı, temel oyun ve simülasyon sistemleri tamamlanana kadar ertelenir.

## 4. Planlanan tasarım başlıkları

Dil çalışması başladığında aşağıdaki konular bütünlüklü bir tasarım süreci içinde ele alınacaktır:

### 4.1. Ses ve yazı sistemi
- Kullanılacak sesler ve ses sınıfları.
- Harfler ve ses-harf eşlemesi.
- Hece yapısı ve izin verilen ses birleşimleri.
- Vurgu, telaffuz ve kelime akışı.
- Yazım, büyük/küçük harf ve özel işaret kuralları.

### 4.2. Kelime oluşturma
- Kök ve gövde yapısı.
- Ön ek, son ek ve diğer türetme biçimleri.
- Birleşik kelimeler.
- İsim, sıfat, fiil ve diğer sözcük sınıflarının oluşturulması.
- Yeni kavramlar için terim üretme ilkeleri.

### 4.3. Gramer ve cümle yapısı
- İsimlerde sayı, hâl ve iyelik.
- Zamirler ve işaret sözcükleri.
- Sıfatların ve belirteçlerin kullanımı.
- Fiil çekimleri, zaman, görünüş, kip ve olumsuzluk.
- Soru, emir, koşul ve birleşik cümle yapıları.
- Temel cümle dizilişi ve sözdizimi.

### 4.4. Sözlük ve anlam sistemi
- Temel kavram sözlüğü.
- Köklerin anlam alanları.
- Eş anlamlılık, çok anlamlılık ve karşıt anlam.
- Kültürel, tarihî, dinî ve toplumsal kavramlar.
- Kişi, hanedan, halk, coğrafya ve unvan adlandırma kuralları.

### 4.5. Tarihsel ve törensel kullanım
- Dilin eski ve çağdaş biçimleri.
- Gerekirse lehçeler ve bölgesel farklılıklar.
- Günlük konuşma ile resmî/törensel dil ayrımı.
- Kadim metinlerde korunmuş arkaik biçimler.
- Yazı geleneği ve yazıt üslubu.

## 5. Kullanım alanları

Dil yeterince geliştirildiğinde aşağıdaki içeriklerin tamamında ortak kurallarla kullanılacaktır:

- Kutsal metinler ve dinî anlatılar.
- Dualar, ilahiler, ayin ve tören sözleri.
- Kehanetler, yeminler ve kutsal antlaşmalar.
- Kadim yazıtlar, kitabeler, mezar yazıları ve tarihî belgeler.
- Kişi, hanedan, aile, halk ve topluluk adları.
- Şehir, bölge, dağ, nehir, deniz ve diğer coğrafi adlar.
- Unvanlar, makamlar, kurumlar ve askerî rütbeler.
- Kültürel kavramlar, gelenekler ve gündelik ifadeler.
- Oyun içi kitaplar, belgeler, diyaloglar ve keşfedilebilir metinler.

Kutsal metinler ve özel isimler, dilin ses ve gramer kuralları belirlendikten sonra üretilecektir. Böylece farklı içeriklerde birbirinden kopuk adlandırma biçimleri oluşmayacaktır.

## 6. Uzun vadeli çıktı hedefleri

Dil tasarımı başlatıldığında hedeflenen ana çıktılar şunlardır:

- Dilin sesbilim ve yazım standardı.
- Dilbilgisi başvuru belgesi.
- Kökler ve türetme kurallarını içeren ana sözlük.
- Özel isim ve yer adı üretim rehberi.
- Kutsal/törensel metin yazım rehberi.
- Örnek cümleler ve Türkçe karşılıkları.
- Mevcut 42 takvim adının dil içindeki biçim ve anlamlarının kaydı.
- Oyun içeriğinde kullanılacak terimlerin tutarlı tutulmasını sağlayan editoryal kurallar.

## 7. Kapsam ve bağımlılıklar

Bu taslak mevcut Aşama 5 Dünya Takvimi uygulamasının kapsamını genişletmez. Takvimdeki 42 ad, takvim verisi olarak kullanılmaya devam eder; tam dil gramerinin geliştirilmesi bu aşamanın teknik kabul koşulu değildir.

Dil tasarımı için ayrı bir çalışma planı ve ayrı kabul ölçütleri hazırlanacaktır. O çalışma başlamadan önce Eldoria'nın temel oyun mimarisi ve öncelikli oynanış sistemleri için belirlenen geliştirme hedefleri esas alınacaktır.

**Uzun vadeli karar:** Eldoria'nın kutsal metinleri, kadim yazıtları ve özel isimleri için ortak, tutarlı ve evrene özgü bir kurmaca dil oluşturulacaktır. Bu çalışma şimdilik tasarım arşivinde bekletilecek; oyun temelleri inşa edildikten sonra başlatılacaktır.
