# Eldoria — Teknik Standartlar

- Durum: Aşama 0 önerisi
- Sürüm: 0.1
- Ana dil: C++20

Bu belge, Eldoria kaynak kodunun yazım, derleme, test ve bağımlılık yönetimi için başlangıç standartlarını tanımlar. Araç sürümleri kurulum ve CI aşamasında doğrulanıp sabitlenecektir.

## 1. Dil ve derleyici

- Ana dil standardı C++20 olacaktır.
- Derleyici olarak GCC, geliştirme ortamı olarak MSYS2 UCRT64 tercih edilir.
- Derleyici sürümü ve hedef mimari CI yapılandırmasında açıkça belirtilecektir.
- Derleyiciye özel uzantılar, gerekçesi belgelenmeden kullanılmayacaktır.
- Uyarılar mümkün olduğunca açık tutulacak; uyarılar sessizce bastırılmayacaktır.
- C++ standardı veya derleyici sürümü yükseltmeleri ayrı ve testli değişiklikler olacaktır.

## 2. IDE ve geliştirme ortamı

- VS Code önerilen editördür.
- C/C++ uzantısı, CMake Tools ve CMake Language Support kullanılabilir.
- Proje yapılandırması editörün kişisel ayarlarına bağımlı olmayacaktır.
- Gerekli ayarlar ve derleme komutları depo içinde belgelenmelidir.
- Yerel geliştirme ile CI aynı CMake hedeflerini kullanmalıdır.

## 3. Derleme sistemi

- CMake zorunlu derleme sistemi olacaktır.
- Ninja önerilen yerel build generator'ıdır.
- Derleme yapılandırması CMakePresets.json üzerinden paylaşılacaktır.
- Debug ve Release yapılandırmaları bulunacaktır.
- Üçüncü taraf bağımlılıklar mümkün olduğunca sürümlenmiş ve tekrarlanabilir şekilde yönetilecektir.
- Üretilen build klasörleri Git'e eklenmeyecektir.

## 4. Kod düzeni

- Başlık dosyaları `.hpp`, uygulama dosyaları `.cpp` uzantısı kullanır.
- Namespace isimleri küçük harfli ve proje alanına özgü olacaktır; önerilen kök namespace `eldoria`.
- Tür, fonksiyon ve değişken adları tutarlı bir adlandırma standardına uyacaktır.
- Genel arayüzler küçük tutulur; uygulama ayrıntıları mümkün olduğunca kaynak dosyalarında kalır.
- Her modülün açık bir public API sınırı bulunur.
- Global değiştirilebilir durumdan kaçınılır.
- Sahiplik ve yaşam süresi açık olmalıdır; gereksiz raw owning pointer kullanılmaz.
- Hata durumları açıkça temsil edilir; sessiz hata yutulmaz.
- Kod yorumları ne yaptığını tekrarlamak yerine neden önemli bir karar alındığını açıklar.

Ayrıntılı biçimlendirme kuralları `.clang-format` dosyasında sabitlenecektir.

## 5. Kod kalitesi

- clang-format kod biçimlendirmesi için kullanılacaktır.
- clang-tidy statik analiz için kullanılacaktır.
- Derleyici uyarıları ve statik analiz bulguları düzenli olarak ele alınacaktır.
- Otomatik düzeltmeler gözden geçirilmeden topluca uygulanmayacaktır.
- Bir teknik borç bilinçli olarak erteleniyorsa gerekçesi kaydedilecektir.

## 6. Test standardı

- Catch2 önerilen C++ test çatısıdır.
- Testler `tests/` altında modül yapısını izler.
- Test edilebilir mantık pencere veya grafik bağlamı gerektirmemelidir.
- Deterministik algoritmalar için sabit seed'li testler yazılır.
- Rastgele testler başarısız olduğunda seed ve girdiler raporlanabilir olmalıdır.
- Her hata düzeltmesi mümkünse hatayı yeniden üreten regresyon testi içermelidir.
- Birim, entegrasyon, uzun süreli simülasyon ve performans testleri birbirinden ayrılmalıdır.

## 7. Git ve GitHub

- `main` kararlı ve korunmuş dal olarak tutulacaktır.
- Geliştirme, adlandırılmış özellik veya çalışma dallarında yapılacaktır.
- Mimari kararlar ve teknik standartlar kodla birlikte sürümlenir.
- Commit mesajları yapılan değişikliği açıkça ifade eder.
- Büyük mimari değişiklikler Architecture Decision Record (ADR) ile belgelenir.
- Derleme çıktıları, geçici dosyalar ve kişisel IDE ayarları depoya eklenmez.
- Bir aşama, test sonuçları ve kabul ölçütleri kaydedilmeden tamamlandı sayılmaz.

## 8. Bağımlılık politikası

Yeni bir üçüncü taraf kütüphane eklenmeden önce:

1. İhtiyaç ve kullanım alanı açıklanır.
2. Lisans ve bakım durumu incelenir.
3. Platform ve derleyici uyumluluğu doğrulanır.
4. Projeye getirdiği boyut ve bağımlılık zinciri değerlendirilir.
5. Mümkünse küçük bir teknik prototip yapılır.
6. Sürümü sabitlenir ve ekleme gerekçesi belgelenir.

Başlangıç teknoloji adayları:

| Araç | Rol | Durum |
|---|---|---|
| GCC / MSYS2 UCRT64 | C++ derleyici ve Windows araç zinciri | Tercih |
| CMake | Derleme tanımı | Seçildi |
| Ninja | Build generator | Önerilen |
| SDL3 | Pencere, giriş ve platform katmanı | Seçildi; ilk görsel prototipte |
| Catch2 | Otomatik test | Seçildi |
| clang-format | Biçimlendirme | Seçildi |
| clang-tidy | Statik analiz | Seçildi |
| nlohmann/json | JSON okuma/yazma | Aday; ihtiyaçta eklenecek |
| SQLite | Kalıcı yapılandırılmış veri | Aday; kayıt tasarımında değerlendirilecek |
| Tracy | Performans profilleme | Aday; performans aşamasında |
| Vulkan | Grafik API'si | Henüz seçilmedi; teknik prototip sonrası karar |

## 9. Veri ve kayıt ilkeleri

- Dünya üretim tohumu, üretim sürümü ve yapılandırma bilgileri kaydedilebilir olmalıdır.
- Prosedürel temel veri ile sonradan değişen dünya durumu ayrılmalıdır.
- Kalıcı veri biçimleri sürüm bilgisi taşımalıdır.
- Bozuk veya uyumsuz kayıtlar açık hata üretmelidir.
- JSON ilk aşamada insan tarafından okunabilir yapılandırma ve test verileri için kullanılabilir; yüksek hacimli simülasyon verisinin tamamı JSON'a zorlanmaz.
- SQLite ancak erişim, sorgu ve kayıt gereksinimleri netleştiğinde eklenir.

## 10. Performans ve eşzamanlılık

- Önce ölç, sonra optimize et ilkesi uygulanır.
- Simülasyon zaman adımı render kare hızından bağımsızdır.
- İş parçacıkları, veri sahipliği ve senkronizasyon sözleşmeleri tanımlanmadan eklenmez.
- Determinizmi bozabilecek eşzamanlı rastgele sayı üretimi kontrol altında tutulur.
- Profil sonuçları olmadan karmaşık bellek havuzları veya özel allocator'lar yazılmaz.

## 11. CI kalite kapısı

İlk CI hattı en azından şunları hedefler:

1. CMake yapılandırması,
2. Debug derlemesi,
3. otomatik testlerin çalıştırılması,
4. biçimlendirme kontrolü,
5. statik analiz için belirlenmiş hedefler.

CI platformu ve tam iş akışı Aşama 1'de kurulup doğrulanacaktır.
