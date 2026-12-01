# Aşama 5 — Dünya Takvimi Uygulama Kaydı

## Veri sözleşmesi ve sahiplik

`WorldCalendarDefinition` sabit takvim şablonunu (kimlik, sürüm, zaman oranları, sıralı aylar, 30 gün adı ve mevsim aralıkları) taşır. Standart Eldoria şablonu 12 ay, ay başına 30 gün, yıl başına 360 gün ve 90 günlük dört mevsim içerir.

`WorldCalendarEpoch` her World Instance'a ait başlangıç eşlemesidir: başlangıç tick'i, yıl/ay/gün ve gün içi saat. WorldTick 0 varsayılan başlangıç tick'idir ve instance başlangıç tarihini temsil eder. Genel WorldDefinition/WorldInstance sınıfları mevcut depoda henüz bulunmadığından bu aşama yalnızca bağımsız epoch sözleşmesini sağlar; ileride epoch WorldInstance tarafından sahiplenilmelidir. Takvim şablonu WorldDefinition kapsamındadır.

## Dönüşüm ve hata davranışı

1 saniye 60 tick, dakika 3.600 tick, saat 216.000 tick, gün 5.184.000 tick'tir. Dönüşüm epoch tick'inden güvenli fark alır; tamsayı bölme/kalan işlemleriyle gün, ay, mevsim, yıl ve gün içi saati hesaplar. Kayan nokta, sistem saati ve bekleme kullanılmaz. Yıl/ay/gün 1 tabanlıdır. Geçersiz tanım/epoch ve epoch öncesi tick açık hata verir; temsil edilemeyen yıl taşma hatası verir.

## Prosedürel başlangıç

`make_procedural_calendar_epoch` dünya seed'i, kararlı instance anahtarı ve yıl aralığından başlangıç epoch'u üretir. Aynı girdiler aynı sonucu verir. Farklı instance'lar bağımsız anahtar ve epoch kullanır. Algoritma değişikliği world-generation sürüm değişikliği gerektirir.

## Mimari sınırlar

WorldClock tek zaman otoritesidir; SimulationRuntime tek ilerletme yetkilisidir. WorldCalendar yalnızca tick'i yorumlar ve WorldClock'u değiştirmez. SDL3 bağımlılığı eklenmemiştir. Save/load ve genel dünya modeli uygulaması kapsam dışıdır.

## Test kapsamı

Catch2/CTest testleri sözlük ve takvim yapısını, ay/mevsim/yıl sınırlarını, gün içi saat devrini, tick 0 ve sıfır dışı epoch'u, çok yıllı dönüşümü, instance bağımsızlığını, prosedürel deterministik başlangıcı, geçersiz veriyi ve uint64 yıl sınırını kapsar. Gerçek sleep veya sistem saati kullanılmaz.
