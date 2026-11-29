# ADR-0004: Bağımsız, Ortak ve Senaryo Tabanlı Dünya Oturumları

- Durum: Kabul edildi
- Tarih: 2026-11-29
- Karar alanı: Dünya tanımı, yeni oyun ve kayıt oturumu

## Bağlam

Eldoria'nın prosedürel dünya üretimi, her yeni oyun kaydının farklı bir dünya oluşturabilmesini sağlamalıdır. Bununla birlikte tasarlanmış senaryolar, sabit başlangıç dünyaları ve aynı başlangıç dünyasını kullanan birden fazla oyun kaydı da desteklenmelidir.

Bu ihtiyaçlar için birbirinden kopuk dünya motorları geliştirmek; üretim, simülasyon ve kayıt sistemlerinde tekrar ve tutarsızlık oluşturur.

## Karar

Eldoria tek bir ortak dünya altyapısı üzerinde üç dünya başlatma biçimini destekleyecektir:

### A. Bağımsız prosedürel dünya

- Her yeni oyun kaydı yeni bir dünya seed'i alabilir.
- Seed ve üretim yapılandırması ilgili dünya tanımına kaydedilir.
- Her oyun kaydı kendi World Instance ve Save Game durumuna sahip olur.
- Aynı seed ve aynı üretim/içerik sürümleriyle aynı başlangıç dünyası yeniden üretilebilir.

### B. Ortak veya sabit dünya tanımı

- Birden fazla oyun oturumu aynı World Definition ve başlangıç koşullarını kullanabilir.
- Bu, tek oyunculu kayıtların canlı dünya durumlarını otomatik olarak paylaşması anlamına gelmez.
- Her kayıt bağımsız ilerleyebilir ve kendi değişikliklerini saklayabilir.

### C. Özel senaryo

- Önceden hazırlanmış coğrafya, yerleşimler, topluluklar, tarihsel başlangıç durumu ve senaryo kuralları kullanılabilir.
- Senaryo, ortak dünya altyapısına girdi sağlayan sürümlenmiş bir tanım olarak ele alınır.
- Senaryo verileri prosedürel üretimi tamamen devre dışı bırakmak zorunda değildir; hazırlanmış ve prosedürel üretilmiş içerik birlikte kullanılabilir.

## Kavramsal veri ayrımı

- **World Definition:** Dünya kimliği, seed, üretim sürümü, parametreler ve senaryo referansı.
- **World Instance / Session:** Bir oyun oturumunun canlı dünya durumu, simülasyon zamanı ve gerçekleşmiş olayları.
- **Save Game:** Oturumun devam ettirilmesi için gereken kalıcı durum ve referanslar.

Bir World Definition birden fazla bağımsız World Instance tarafından kullanılabilir.

## Çok oyunculu kapsamı

Ortak dünya tanımı, oyuncuların aynı anda aynı canlı dünya durumunu paylaşacağı anlamına gelmez. Eşzamanlı çok oyunculu veya kalıcı çevrimiçi dünya; sunucu otoritesi, ağ senkronizasyonu, eşzamanlı kayıt ve çatışma çözümü gibi ayrı gereksinimler doğurur. Bu ADR bunları karara bağlamaz.

## Gerekçeler

- Bağımsız prosedürel oyun deneyimini destekler.
- Tasarlanmış ve tarihsel senaryoların önünü açar.
- Aynı üretim ve simülasyon sistemlerinin yeniden kullanılmasını sağlar.
- Dünya tanımı ile oyuncu ilerleyişini birbirinden ayırır.
- Gelecekte çok oyunculu tasarımı zorunlu kılmadan genişleme alanı bırakır.

## Sonuçlar ve riskler

- Seed tek başına dünya tekrar üretilebilirliği için yeterli değildir; üretim ve içerik sürümleri de kaydedilmelidir.
- Dünya tanımı ve canlı oturum durumu farklı veri yaşam döngülerine sahiptir.
- Prosedürel başlangıç verileri ile senaryo tarafından sağlanan sabit verilerin öncelik kuralları tanımlanmalıdır.
- Birden fazla oturum aynı tanımı kullanırken tanım verisi değiştirilemez/sürümlenmiş olmalıdır.
- Kayıt sistemi dünya tanımına referans vermeli ve oturuma ait değişiklikleri ayrıca saklamalıdır.

## Açık konular

- Seed oluşturma ve kullanıcı tarafından seed girme politikası,
- üretim algoritması ve içerik sürümleme stratejisi,
- senaryo verisinin prosedürel üretim aşamalarına nasıl katılacağı,
- ortak dünya tanımının paketlenmesi ve dağıtılması,
- çok oyunculu ortak canlı dünya gereksinimleri.

## Kabul ölçütü

Bir teknik prototip:
1. farklı seed'lerle farklı başlangıç dünyaları oluşturabilmeli,
2. aynı seed ve aynı sürümlerde aynı başlangıç dünya tanımını yeniden üretebilmeli,
3. aynı dünya tanımından iki ayrı oturum oluşturabilmeli,
4. oturumlardan birinde yapılan değişikliğin diğer oturumu etkilemediğini gösterebilmeli,
5. önceden tanımlı senaryo başlangıç verisini aynı dünya altyapısına yükleyebilmelidir.
