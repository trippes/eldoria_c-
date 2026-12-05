# GY-07 — Ecology and Living Systems: Implementation & Acceptance Record

> Contract reference: `docs/architecture/stage-7-ecology-living-systems-contract.md` on `docs/foundation`.
> This record is maintained on the implementation branch; the foundation contract is not edited here.

## Scope and implementation

GY-07 implementation branch: `feature/ekoloji-ve-canli-sistemleri`.

Implemented modules:
- `include/eldoria/ecology/` and `src/ecology/`: versioned deterministic procedural plant/animal species catalog, macro-cell plant communities and animal populations, validation, canonical hashes, initial distribution.
- `include/eldoria/simulation/ecology_simulation.hpp` and `src/simulation/ecology_simulation.cpp`: daily ecological transitions, seasonal habitat reassessment, food/predation/reproduction/mortality, adjacent cardinal movement, deterministic stable population IDs, scheduled daily pipeline integration.
- `include/eldoria/simulation/persistence/ecology_snapshot_participant.hpp` and `src/simulation/persistence/ecology_snapshot_participant.cpp`: bounded versioned canonical serialization, chunked snapshot participants, restore validation and continuation state.
- `include/eldoria/generation/macro_geography.hpp` / `src/generation/macro_geography.cpp`: explicit cardinal, non-wrapping macro-neighbor lookup used by ecological movement.
- Ecology tests and `tests/ecology/ecology_benchmark.cpp`.

The ecology update is not a 60-Hz system. It is scheduled on the WorldClock-derived day boundary in the world-state-transition phase. The daily update stages a copied state and publishes only after validation. RNG is isolated and versioned for species generation; ecological daily transitions use deterministic fixed-point/integer calculations and stable ordering.

## Acceptance evidence

| Contract criterion | Evidence |
|---|---|
| Plant community / animal population macro abstraction | Ecology state records; deterministic generation tests |
| Procedural deterministic species catalog with version and canonical hash | `species_catalog_tests.cpp`; generation repeatability test |
| Cardinal adjacent movement, no diagonal or wrap | `macro_neighbor_tests.cpp`; plant spread and animal movement simulation tests |
| Daily/seasonal cadence, not per-frame | WorldClock-boundary pipeline test; daily/seasonal simulation tests |
| Sequential day guard and deterministic long run | `Ecology completes a deterministic 360-day seasonal run` |
| Runtime schedule and canonical direct stepping equivalence | `Runtime daily schedule matches canonical sequential stepping over 360 days` |
| Pause/time-skip same canonical schedule | Time advancement uses SimulationRuntime pipeline; 360-day runtime schedule equivalence test |
| Save/load canonical catalog and ecological continuation | Persistence roundtrip and malformed/incomplete chunk rejection tests |
| Bounded, fixed-width/chunked snapshot | Snapshot chunk caps, schema/magic/hash validation, malformed input tests |
| Profiles and baseline metrics | Attached CI artifact `ecology-benchmark.csv`, Small/Medium/Large |
| Linux and Windows toolchain validation | C++ CI matrix; latest follow-up run linked below when completed |

Additional integration coverage added after the initial CI attempt: a dedicated `TimeSkipController` test runs a 360-day compressed cadence through the actual `SimulationRuntime` time-skip path and compares the canonical ecology state/hash with sequential daily stepping. The calendar fixture uses the repository's validated four-season structure.

## Resource budget and baseline

GY-07 adopts the contract's **4 GiB target-machine ceiling** as the ecology process peak-RSS budget. Measurements are Linux Release CI, GCC/CMake Release, process peak RSS (including retained macro-geography/climate artifacts and ecology data); this is not a claim about total system-wide memory use. No inherited GY-05/GY-06 threshold was applied.

Large profile: 2048 × 1024 = 2,097,152 macro samples.
- Peak measured RSS: **3,028,844,544 bytes (2.82 GiB)**, below the 4 GiB ceiling by 1,266,122,752 bytes (~1.18 GiB).
- Canonical ecology snapshot payload: **196,816,594 bytes (~187.7 MiB)**.
- Climate generation: 832.036 ms.
- Initial distribution: 1,223.86 ms.
- Snapshot encode: 76.9405 ms.
- Snapshot restore/validation: 838.621 ms.
- One daily update: 8,053.95 ms.
- One seasonal reassessment: 7,258.73 ms.

Small profile (128 × 64) ran and compared 360-day canonical normal stepping with its sequential time-skip equivalent; the states matched. Medium and Large profiles successfully measured catalog, distribution, snapshot, daily and seasonal operations. CI does not claim a 360-day Large-profile run: the current long-run equivalence case is Small, while the larger profiles are operation/memory baselines. No arbitrary millisecond acceptance threshold was introduced.

## CI evidence

Final full-matrix verification and benchmark evidence: [GitHub Actions run 47500976301](https://github.com/trippes/eldoria_c-/actions/runs/47500976301), head `e9c4537c8cf31a3c1339570951aa1cc0eb93e743`.
All six jobs passed:
- Ubuntu Debug — build and automated tests
- Ubuntu Release — build and automated tests
- Windows MSYS2 UCRT64 Debug — build and automated tests
- Windows MSYS2 UCRT64 Release — build and automated tests
- C++ formatting and static analysis
- GY-07 Small/Medium/Large Release benchmark execution and artifact upload

The initial Windows attempt exposed the benchmark's Windows SDK prerequisite ordering (`windows.h` must precede `psapi.h`); the include order was corrected, clang-format validated it, and both Windows configurations subsequently passed.

## Known limits / review notes

- Initial population state is macro-cell aggregate data, not individual animal agents.
- Movement is cardinal and one-neighbor-per-transition; no pathfinding or multi-cell migration.
- Long-run canonical comparison is 360 days on Small profile; Large is measured for memory and one-day/season operations, not 360 days.
- The benchmark's large-profile peak leaves a measurable margin under 4 GiB, but this remains a tight budget on a 4-GiB machine when other applications are resident. The game should enforce world/profile admission based on measured/budgeted memory, not assume the full 4 GiB is exclusively available.
