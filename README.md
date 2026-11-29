# Eldoria

Eldoria, C++20 ile geliştirilen bağımsız bir yaşayan dünya rol yapma ve simülasyon oyunudur.

## İlk geliştirme odağı

İlk kodlama çalışması, bütün oyun sistemlerinin ortak zaman çizelgesini sağlayacak Dünya Zamanı Çekirdeğidir. Dünya üretimi, harita, karakter, NPC, ekonomi veya diğer oyun sistemleri bu çekirdek doğrulanmadan geliştirilmeyecektir.

İlk çekirdek şu sözleşmeleri sağlar:

- `WorldTick`: 64 bitlik monoton dünya zamanı birimi.
- `WorldClock`: Her dünya oturumu için tek otoriter tick konumu.
- Dünya saatini ilerletme yetkisi yalnızca ilerideki `SimulationRuntime` bileşenine aittir.

## Gereksinimler

- C++20 uyumlu derleyici
- CMake 3.25 veya üzeri
- Ninja
- Test bağımlılığı Catch2 v3.8.1 (CMake FetchContent ile alınır)

## Yapılandırma, derleme ve test

Debug:

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Release:

```powershell
cmake --preset release
cmake --build --preset release
ctest --preset release
```

İlk yapılandırmada Catch2, CMake FetchContent üzerinden indirilir. Bu nedenle ilk yapılandırma sırasında internet bağlantısı gerekir.

## Mimari belgeler

Mimari kararlar ve geliştirme yol haritası `docs/` altında tutulur.

## Current time-core implementation

The initial implementation includes `WorldTick`, the read-only `WorldClock`
interface, and `SimulationRuntime` for converting elapsed real time into
pending 60 Hz world ticks. Fractional time and unprocessed whole ticks are
carried between updates. Each call to `step_one_tick()` advances the world
clock by exactly one tick; pause prevents both new time accumulation and
simulation-step execution. Invalid durations and tick-counter overflow are
rejected before state is committed.

The runtime currently provides the clock-driving foundation only. A
platform-independent `MonotonicClock` contract can supply monotonic nanosecond
samples to `SimulationRuntime`; the first sample establishes a baseline, and
subsequent samples are converted into elapsed time. Pause/resume resets that
baseline so paused wall time is not accumulated. The current tests use a
controlled fake clock. A production platform adapter (including any SDL3
integration) has not been added yet.

Calendar conversion, event scheduling, action execution, time skipping,
persistence, and per-system simulation stepping remain subsequent
implementation stages.
