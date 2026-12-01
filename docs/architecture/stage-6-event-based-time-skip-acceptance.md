# Aşama 6 — Olay Tabanlı Zaman Atlaması Teknik Kabul Kaydı

- Durum: Uygulama ve doğrulama kaydı
- Dal: `feature/world-time-core`
- Plan: [Aşama 6 planı](stage-6-event-based-time-skip-plan.md)
- Teknik tasarım: [Aşama 6 teknik tasarımı](stage-6-event-based-time-skip-design.md)

## Kabul kontrol listesi

Bu kayıt uygulama ve CI sonuçları tamamlandıkça güncellenecektir. Aşağıdaki maddeler yalnızca ilgili kanıtlar elde edildiğinde başarılı olarak işaretlenir.

- [ ] İstek/sonuç sözleşmeleri ve 60 Hz süre dönüşümü
- [ ] Taşma, sıfır süre ve stale başlangıç koruması
- [ ] WorldClock yalnızca SimulationRuntime commit'iyle ilerler
- [ ] Scheduler olay sınırlarına göre segmentleme ve handler'ın yeni olay eklemesi
- [ ] Due-events / Post-simulation events ve deterministik sıra
- [ ] Kritik olmayan olaydan sonra devam
- [ ] Kritik olayın işlenmesi ve tick commit'inden sonra kesilme
- [ ] Aynı tick olaylarının tamamlanması ve bağlama göre kritiklik
- [ ] Normal simülasyonla WorldTick/scheduler/iz/RNG/hash eşdeğerliği
- [ ] Toplu ilerleme için güvenli tick-by-tick fallback
- [ ] Güvenli sınırda iptal ve kısmi ilerleme
- [ ] Faz rollback, commit fail-stop ve otomatik retry olmaması
- [ ] Bağımsız World Instance zaman atlaması
- [ ] Önceki aşamaların regresyon testleri
- [ ] Ubuntu Debug/Release ve Windows UCRT64 Debug/Release CI
- [ ] Bağımsız teknik denetim sonucu

## Uygulama ve doğrulama kanıtı

Henüz nihai teknik kabul verilmemiştir. Dört CI yapılandırmasının sonuçları, test sayısı, commit SHA ve denetim bulguları son doğrulama sonrasında bu kayda eklenecektir.

## Kapsam dışı

ActionSystem ve faaliyet oyun kuralları Aşama 7; save/load ve persistence Aşama 8 kapsamındadır. Gerçek savaş, sağlık, NPC, tehlike, UI, SDL3, offline ilerleme ve genel hız çarpanı bu aşamada uygulanmaz.

Bağımsız denetim yapılmadıysa bu kayıt açıkça belirtilecek; uygulama sonrası öz inceleme bağımsız denetim olarak sunulmayacaktır.
