# GY-08 — Kaynaklar ve Doğal Döngüler Kapanış Raporu

- Tarih: 2026-12-07
- Mimari belge dalı: docs/foundation
- Uygulama dalı: feature/kaynaklar-ve-dogal-donguler
- Karar: **Mevcut GY-08 çalışma kapsamı kullanıcı kararıyla şimdilik kapatıldı.**
- Teknik kabul: **Verilmedi.**
- Devir: Açık kalite ve performans kapıları GY-09 sırasında toplu değerlendirmeye alınacak.

## 1. Kapanışın anlamı

2026-12-07 tarihinde kullanıcı, GY-08 çalışmasının mevcut kapsamıyla daha fazla uzatılmadan şimdilik kapatılmasını ve kalan konuların GY-09 sırasında toplu olarak ele alınmasını istedi. Bu rapor söz konusu çalışma/kapsam kararını kaydeder.

Bu kapanış, tüm teknik kabul ölçütlerinin geçtiği, tüm kalite kapılarının yeşil olduğu veya resmî teknik kabul verildiği anlamına gelmez. Uygulama kanıtları ve açık kapılar [GY-08 Kabul Kaydı](stage-8-natural-resources-cycles-acceptance.md) içinde korunur. Bağlayıcı davranış ve kapsam sınırları [GY-08 Teknik Sözleşmesi](stage-8-natural-resources-cycles-contract.md) ile [Evrensel Kaynak Kataloğu v1.0](stage-8-universal-resource-catalog-v1.md) belgelerindedir.

## 2. Kapsam özeti

GY-08 kapsamında mevcut uygulama dalında aşağıdaki sistemler oluşturulmuştur:

- 48 kararlı kimlikli evrensel doğal kaynak türü kataloğu.
- 34 biyolojik olmayan etkin kaynak sağlayıcısı; 14 biyolojik tür katalogda tanımlı ancak GY-07 authoritative harvest/yield provider ve doğrulanmış çıkarım entegrasyonu olmadığı için etkinleştirilmemiştir.
- MacroGeography ve ClimateBiomes girdileriyle deterministik kaynak dağılımı ve stok üretimi.
- Kaynak kapasitesi, transactional günlük stok ledger'ı, yenilenme, tüketim/çıkarım, doğal kayıp, kapasite taşması ve karşılanmayan talep muhasebesi.
- Canonical serialization/deserialization, content/metadata/snapshot hash ve SaveGame SnapshotParticipant köprüsü.
- GenerationGraph/GenerationContext artifact üretimi ve SimulationPipeline günlük geçişi/time-skip catch-up bağlantısı.
- GY-07 EcologyState biyokütlesi için ikinci authoritative stok oluşturmayan salt-okunur aggregate projection.
- Deterministik, soyut oyun katsayılarına dayalı günlük freshwater/saltwater sağlayıcısı; fiziksel meteoroloji veya hidrodinamik model değildir.

Bu liste uygulama/kabul kaydındaki kapsam envanterinin özetidir; her madde için bağımsız ve son-commit doğrulaması olduğu iddiası değildir.

## 3. Doğrulama kanıtlarının sınırı

Son kaydedilmiş CI kanıtı:

- CI run #590: https://github.com/trippes/eldoria_c-/actions/runs/47893379914
- Kanıtın bağlı olduğu uygulama commit'i: f8b7692136070aeb85b678d5f847448b4e54e03b
- Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug ve Windows MSYS2 UCRT64 Release build + CTest işleri başarılıdır.
- clang-format --dry-run --Werror başarısız olmuştur; raporlanan dosyalar kabul kaydında listelenmiştir.
- Formatting işi başarısız olduğundan clang-tidy adımı çalışmamıştır.
- Benchmark işleri atlanmıştır; Small/Medium/Large ölçümleri, benchmark CSV/raporları ve 4 GiB peak RSS sonucu elde edilmemiştir.

Bu CI sonucu yalnızca belirtilen commit ve run kapsamını doğrular. Daha sonraki uygulama dalı değişikliklerine veya fiziksel 4 GiB hedef makinede performans başarısına genişletilemez. Test senaryolarının kaynak kodda bulunması, son commit'te çalıştırıldıklarını tek başına kanıtlamaz.

## 4. Açık kapılar — GY-09'a devir

Aşağıdaki maddeler GY-08'in bu idari kapanışıyla çözülmüş sayılmaz:

1. **Biçimlendirme:** clang-format --dry-run --Werror başarısızlığının giderilmesi ve kapının başarılı sonucu.
2. **Statik analiz:** clang-tidy'nin çalıştırılması ve başarılı sonuç.
3. **Benchmark:** Small 128×64, Medium 512×256 ve Large 2048×1024 profillerinin generation, serialization, snapshot ve günlük geçiş ölçümleri.
4. **Bellek bütçesi:** Birleşik pipeline tepe RSS ölçümü ve 4 GiB üst sınırına uyumun kanıtlanması; fiziksel hedef makine ölçümü yapılmadıysa CI proxy ile açık ayrım.
5. **Hash/regresyon:** Golden canonical hash fixture'larının ve ilgili determinism/regression doğrulamalarının son uygulama commit'i için kanıtlanması.
6. **Güncel commit kapsamı:** Run #590'ın bağlı olduğu commit'ten sonraki değişikliklerin mevcut kanıtla doğrulanmış gibi sunulmaması.

Kullanıcının talimatı gereği bu kapanış işlemi sırasında yeni CI/workflow veya benchmark çalışması başlatılmayacaktır. Bu maddeler GY-09 planlama/denetiminde toplu olarak ele alınacaktır.

## 5. Katalog ve erişilebilirlik istisnası

Evrensel katalog 48 tür içerir; bu sayı etkin runtime sağlayıcısı sayısı değildir. İlk uygulamada 34 biyolojik olmayan tür etkin durumdadır. 14 biyolojik tür katalogda korunur fakat GY-07 authoritative harvest/yield provider, tür bazlı yield tanımı ve GY-08 generation/ledger entegrasyonu tamamlanmadığı için etkin değildir.

Bu 14 tür:
- etkin kaynak sayısına dahil değildir,
- stok/generation garantisi almaz,
- dünya ölçeğinde erişilebilirlik garantisine dahil değildir,
- salt-okunur EcologyState biyokütle projection'ı üzerinden çıkarılabilir/hasat edilebilir kabul edilmez.

Teknik sözleşmedeki dünya ölçeği erişilebilirlik garantisi yalnızca runtime'da etkinleştirilmiş ve ilgili generation/provider/test koşullarını karşılayan core/essential ve progression kaynaklarına uygulanır. Rare/strategic türler için dünya çapında minimum bulunabilirlik garantisi yoktur.

## 6. Devir ilkesi

GY-09 sırasında bu rapor ve GY-08 kabul kaydı birlikte incelenmelidir. Açık kalite kapıları için yeni doğrulama yapılırsa sonuçlar mevcut kanıtın üzerine tarih/commit/run bağlantısıyla eklenmelidir; eski CI sonucu yeni commit için kanıt olarak yeniden yorumlanmamalıdır.

GY-08'in bu raporla kaydedilen idari kapanışı, GY-09 toplu değerlendirmesinde açık maddelerin yeniden ele alınmasına engel değildir. Bu rapor kod değişikliği veya teknik kabul onayı değildir.
