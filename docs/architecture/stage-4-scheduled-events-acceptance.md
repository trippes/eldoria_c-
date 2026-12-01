# Aşama 4 Kapanış Kaydı — Deterministik Zamanlanmış Olay Sistemi

- Durum: **Tamamlandı**
- Tarih: 2026-12-01
- Depo: trippes/eldoria_c-
- Dal: feature/world-time-core
- Doğrulanan uygulama commit'i: 8c67d973457a69b29479bc32ec9c95cbf586ddf2
- GitHub Actions run: [46621993856](https://github.com/trippes/eldoria_c-/actions/runs/46621993856)

## 1. Teslim edilen altyapı

- Mevcut EventOrderKey ve StableSequenceGenerator sözleşmeleri üzerine SimulationScheduler eklendi.
- EventId ile stable_sequence birbirinden bağımsız tutuldu; iki sayaçta da uint64 taşması açık hata üretir.
- EventRecord, kararlı ASCII event_type ve sıfır olmayan schema_version taşıyan opak EventPayload eklendi.
- Scheduler; schedule, cancel, contains, next_scheduled_tick, pending_events, take_due_events, complete ve fail davranışlarını sağlar.
- Olay yaşam döngüsü Pending → Claimed → Completed olarak uygulanır. Yalnızca Pending olay iptal edilir; yalnızca Claimed olay tamamlanır veya tekrar Pending'e bırakılır.
- Handler registry kararlı olay türü kimliğiyle kayıt yapar, duplicate kayıtları reddeder ve scheduler'ın sıralı olay listesini değiştirmeden işler.
- ScheduledEventPipeline, olay sistemini mevcut yedi fazlı pipeline'a bağlar; ikinci bir tick döngüsü oluşturmaz.
- Faz hatasında scheduler checkpoint'i no-throw swap ile geri yüklenir. Commit hatasında runtime'ın fail-stop sözleşmesi korunur; otomatik retry yapılmaz ve açık kurtarma için pre-tick checkpoint sunulur.
- Bekleyen olayların kanonik değer snapshot'ı, gelecek olayları da kapsayan replay/state-hash karşılaştırmasını mümkün kılar.

## 2. Faz ve yaşam döngüsü kabulü

- Due-events fazında vadesi gelmiş Pending olaylar (scheduled_tick, priority, stable_sequence) sırasıyla Claim edilir.
- Due-events sırasında veya bu faz tamamlandıktan sonra Post-simulation events başlamadan önce aynı tick'e eklenen olaylar Post-simulation events fazına yönlendirilir.
- Post-simulation events başladıktan sonra aynı tick'e olay eklemek reddedilir.
- Gelecek tick'e planlama kabul edilir; geçmiş tick'e ve daha önce commit edilmiş tick'e planlama reddedilir.
- Bir tick, vadesi gelmiş olayların tamamı Completed olmadan commit edilemez.
- Handler hatası/faz hatası sonrası scheduler durumu, olay kimlikleri ve sequence üretimi checkpoint'ten geri alınır.
- Commit hatası sonrası belirsiz dünya yan etkilerini otomatik tekrar etmemek için runtime fail-stop kalır. Kurtarma, çağıranın dünya durumunu uzlaştırıp pre-tick checkpoint'i açıkça kullanmasına bağlıdır.

## 3. Test kapsamı

Catch2/CTest kapsamı; EventId ve sequence ayrımı, taşma, sıralama, iptal, bekleyen tick sorgusu, Pending/Claimed/Completed geçişleri, aynı tick faz politikası, duplicate handler reddi, handler yürütme sırası, faz hatasında rollback/retry, commit fail-stop/kurtarma checkpoint'i, deterministik replay hash'i ve pending event snapshot sıralamasını içerir.

Özel pipeline senaryosu üç başlangıç olayı, Due fazında daha yüksek öncelikle oluşturulan aynı-tick olay, Post fazında aynı-tick ekleme reddi ve commit hatası sonrasında olayın pre-tick checkpoint'ten korunmasını kapsar.

## 4. CI doğrulaması

GitHub Actions run 46621993856, commit 8c67d97 için dört yapılandırmanın tamamını başarıyla bitirdi:

| Yapılandırma | Derleme | CTest |
|---|---:|---:|
| Ubuntu Debug | Başarılı | 78/78 |
| Ubuntu Release | Başarılı | 78/78 |
| Windows MSYS2 UCRT64 Debug | Başarılı | 78/78 |
| Windows MSYS2 UCRT64 Release | Başarılı | 78/78 |

**Toplam:** dört ayrı yapılandırmada 312 başarılı test çalıştırması. Yerel makinede değişiklik veya yerel test çalıştırması yapılmadı; kabul kanıtı GitHub Actions çıktısıdır.

## 5. Kapsam sınırları

Takvim, zaman atlaması, ActionSystem, NPC, ekonomi, crafting, savaş, save/load, payload serialization/persistence, multithread, SDL3 ve UI bu aşamanın dışında tutuldu. Handler ve sistem callback'lerinin keyfî dış yan etkileri scheduler checkpoint'i tarafından geri alınamaz; dünya değişiklikleri commit callback'inde atomik yayımlanacak şekilde hazırlanmalıdır.

## 6. Bağımsız denetim notu

Bu çalışma oturumunda Superpowers bağımsız denetim aracı erişilebilir değildi. Bu nedenle bağımsız denetim yapılmış olarak kaydedilmemiştir. Kod ve test kabulü, yukarıdaki dört yönlü CI doğrulamasına dayanmaktadır.
