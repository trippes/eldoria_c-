# Stage 5 — Macro Geography Implementation Contract

- Status: ACCEPTED — Stage 5 implementation and four-way CI acceptance verified
- Branch: `feature/procedural-generation-core`
- Architecture reference: `docs/foundation:docs/architecture/stage-5-macro-geography-plan.md`
- Decision record: `docs/decisions/ADR-0008-macro-geography-contracts.md`

## 1. Scope and layering

The implementation adds macro geography to the existing `eldoria::generation` target. It reuses `GenerationConfiguration`, `GenerationContext`, `GenerationStage`, `GenerationGraph`, `GenerationSeed`, and `DeterministicRng`. It does not add a second graph, alter the Stage 3 address types, alter the Stage 4 seed derivation, or depend on App, Simulation, renderer, or WorldClock.

The public entry point is:

```cpp
core::Result<MacroGeography> generate_macro_geography(
    const GenerationConfiguration& generation,
    const MacroGeographyConfiguration& configuration);
```

Macro sample resolution is owned by `MacroGeographyConfiguration`. It is independent of `ChunkDimensions`. `WorldBounds` remains signed, finite, minimum-inclusive and maximum-exclusive. Physical metres/kilometres are not implied.

## 2. Sample lattice and mapping

The artifact is a row-major `columns × rows` lattice. For one axis with unsigned extent `E`, sample count `N`, and sample index `i`, the start/end offsets are:

```text
q = E / N
r = E % N
boundary(i) = q * i + min(i, r)
sample(i) = [minimum + boundary(i), minimum + boundary(i + 1))
```

The first `r` intervals receive one additional grid address. All arithmetic for extents and signed-coordinate reconstruction is checked or performed in unsigned arithmetic before conversion. The representative coordinate is the lower integer midpoint: `start + (length - 1) / 2`. Empty partitions and sample counts larger than an axis extent are rejected.

The initial safety ceiling is 4,194,304 samples. Configuration admission uses a conservative 88-byte-per-sample working-set estimate plus the maximum configured `MacroContinentSummary` storage and checks it against the configured memory budget before allocation. This is an admission estimate, not a measured peak-RSS result; benchmark measurements remain a closure requirement.

## 3. Configuration and artifact

`MacroGeographyConfiguration` has its own explicit schema version, independent of the Stage 4 `GenerationConfiguration` schema. Unsupported versions are rejected before allocation. It currently exposes:

- configuration schema version,
- sample columns and rows,
- target land fraction in integer parts-per-million,
- minimum/maximum major landmass count,
- minimum major-landmass and island areas in samples,
- integer elevation amplitude,
- mountain threshold in parts-per-million,
- working-memory budget,
- finite-edge outlet enablement.

`MacroGeography` is the single authoritative result. It carries WorldId, WorldBounds, sample dimensions, schema version, seed and row-major samples. Each sample carries an artifact-local landmass ID/kind, a Stage 3 `ContinentId` for major landmasses, mountain-belt ID, signed integer elevation, land/sea and mountain flags, downstream index, drainage terminal and basin ID. The artifact also contains one `MacroContinentSummary` per major landmass. It reuses the existing Stage 3 `ContinentId`, stores sample count and a half-open axis-aligned envelope, and is not a `ContinentRecord`: envelopes can overlap even when the underlying four-connected landmasses do not, so they must not be treated as non-overlapping hierarchy sibling bounds.

Stage-local artifacts share one private build state through typed GenerationContext outputs; large sample arrays are not copied between stages. The final assembly moves the completed sample field into the public artifact.

## 4. Generation DAG

The existing GenerationGraph executes these nine GenerationStage nodes in dependency order:

| Stage | Input | Output / effect |
|---|---|---|
| InputValidation | World Definition and macro config | Validated private build state |
| MacroDomainPartition | WorldBounds and sample dimensions | Allocated row-major sample lattice |
| LandSeaField | Land/sea domain RNG | Exact target-count land mask |
| LandmassClassification | Land mask | Four-neighbour components, stable IDs and major/island/fragment classes |
| MacroReliefField | Land mask and relief domain RNG | Signed integer macro elevation |
| MountainBelts | Relief and mountain domain RNG | Mountain mask and stable connected belt IDs |
| DrainageAndBasins | Elevation, land/sea and edge policy | Acyclic downstream graph, outlet/terminal and basin IDs |
| GeographyValidation | Complete intermediate artifact | Global invariant validation |
| MacroGeographyAssembly | Validated build state | Public MacroGeography artifact |

Every node fails fast through the existing `core::Result` and GenerationGraph diagnostic path.

## 5. Determinism and field algorithms

The seed derivation remains `eldoria-fnv1a64-splitmix64-v1`; PCG32 remains the existing Stage 4 RNG.

Random domains:
- `stage5.land-sea.v1`
- `stage5.macro-relief.v1`
- `stage5.mountain-belts.v1`

Landmass classification and drainage are deterministic transforms and consume no RNG.

Land/sea and broad relief/mountain signals use fixed 9×5 coarse random lattices with integer bilinear interpolation. Land/sea scores are sorted descending, with row-major index as tie-breaker, and the rounded target count is assigned as land. This provides an exact target count and avoids independent per-sample white-noise fragmentation. Connected land components use four-neighbour adjacency. Components are sorted by descending area and then minimum row-major index; artifact-local landmass IDs begin at one. Major components also receive the existing `ContinentId` strong type in that same stable order and produce `MacroContinentSummary` records containing sample count and AABB envelope. Islands and fragments do not claim a `ContinentId`. The summaries are not World Foundation hierarchy records because their envelopes may overlap. A generated major-component count outside the requested range is an explicit failure.

Elevation uses signed 32-bit integer macro-elevation units with zero fractional bits (one integer step per abstract macro-elevation unit); no metre/kilometre conversion is implied. Land samples are at or above sea level; sea samples are below sea level. No floating-point operations participate in generation or hashing.

Mountain candidates are selected from a broad coarse ridge signal and the macro elevation threshold. Four-neighbour connected mountain candidates are grouped and assigned stable belt IDs by descending area, then minimum row-major index. These are macro belt regions, not a geological or tectonic simulation.

## 6. Drainage and basin semantics

The initial drainage algorithm is deterministic four-neighbour local descent:

1. If a land sample touches sea, it points to the lowest-index adjacent sea sample and is an ocean outlet.
2. Otherwise, if enabled, a land sample on the finite WorldBounds edge is a boundary outlet.
3. Otherwise it chooses the lowest neighbouring land sample under `(elevation, row-major index)`, but only if that tuple is strictly lower than its own.
4. If no lower neighbour exists, it is a closed-basin terminal.

The strict lexicographic potential decreases on every land-to-land edge, proving the graph is acyclic, including equal-elevation flats. Basin IDs are propagated in ascending potential order. Ocean-connected drainage uses basin ID zero; closed and boundary terminals receive stable non-zero IDs. A sea sample is never a drainage source. No rainfall, discharge, erosion, river width, or hydrodynamics are calculated.

This is deliberately the local-descent algorithm version recorded in ADR-0008. It is not priority-flood depression filling.

## 7. Canonical content hash

The content hash is FNV-1a 64-bit under identifier `eldoria-macro-geography-fnv1a64-v1`. The implementation feeds canonical fields directly to the hash in explicit order; it never hashes object memory, padding, pointers, or `sizeof(struct)`.

Canonical order (66-byte fixed header before continent/sample records; each summary record is 48 bytes):
1. Eight-byte magic `ELDMGEO1`.
2. Artifact format version (u16), then artifact schema version (u32).
3. WorldBounds min.x, min.y, max.x, max.y (signed i64, little-endian).
4. Columns and rows (u32), continent record count (u32), sample count (u64).
5. For each `MacroContinentSummary` in ascending ContinentId: ID (u64), sample count (u64), bounds min.x, min.y, max.x, max.y (signed i64). The parent WorldId is the artifact's WorldId metadata and is not repeated in content bytes.
6. For each row-major sample: land flag (u8), artifact-local landmass ID (u32), ContinentId value (u64), mountain belt ID (u32), landmass kind (u8), elevation (i32), mountain flag (u8), downstream index (u64), drainage terminal (u8), basin ID (u32).

WorldId is intentionally excluded from content hash and included in the separate generation metadata hash. Metadata also includes seed, seed derivation version, generator ID/version, generation configuration schema and every macro configuration field. FNV-1a is a regression/integrity fingerprint, not a cryptographic authenticity mechanism.

## 8. Tests and verification still required

The Catch2 generation test target includes:
- signed and non-divisible WorldBounds partition coverage,
- invalid configuration and memory-admission checks,
- deterministic output and canonical hash golden fixture,
- land/sea, landmass, relief and mountain-belt invariants,
- downstream bounds and strictly decreasing drainage ordering,
- independent RNG-domain behavior,
- multi-seed land-fraction corpus.

Three separate CTest benchmark processes exercise 128×64, 512×256 and 2048×1024. Each process verifies committed content and metadata hash fixtures for its profile, then records wall time, peak process RSS/working set (including temporary buffers), canonical artifact bytes, in-memory sample/summary bytes, and hashes to a report file. The runner enforces a 256 MiB peak-process-memory ceiling. The initial baseline on the previous integrated CI revision measured 139–149 MB for the large profile; final-revision measurements must be recorded again. The seven-seed regression test also writes land fraction, landmass and mountain-belt counts/area bounds, overlapping continent-envelope pairs, mountain coverage, elevation range and drainage terminal counts to `macro-geography-seed-corpus.txt`; CI uploads this corpus report with the benchmark files. The existing CI workflow uploads reports for each platform/configuration. Wall-clock time is reported but has no hard gate yet because runner variance has not been characterized.

All four CI configurations must pass on the final commit: Ubuntu Debug/Release and Windows MSYS2 UCRT64 Debug/Release. Ruff remains out of scope if the repository contains no Python sources or Ruff configuration; that scope must be checked again at closure.

## 9. Measured benchmark and regression results

Final four-way CI run: [C++ CI — 47139170997](https://github.com/trippes/eldoria_c-/actions/runs/47139170997). All four configurations completed CMake configure, build, 226 CTest cases and benchmark report upload successfully.

| Profile | Samples | Canonical bytes | Elapsed range across four runners | Peak process memory range |
|---|---:|---:|---:|---:|
| Small (128×64) | 8,192 | 295,122 | 1–8 ms | 3.90–5.60 MB |
| Medium (512×256) | 131,072 | 4,718,898 | 17–136 ms | 11.20–12.99 MB |
| Large (2048×1024) | 2,097,152 | 75,497,730 | 401–2,733 ms | 129.2–131.0 MB |

All four benchmark runners remained below the enforced 256 MiB peak-process-memory ceiling. Peak RSS/working set includes temporary allocations. The large profile's in-memory sample array was 100,663,296 bytes; its four macro-continent summaries used 192 bytes. The 4 GiB target is therefore comfortably above the measured CI working set, although the user's physical target machine was not directly benchmarked.

The canonical content and generation metadata hashes were identical in Ubuntu Debug, Ubuntu Release, Windows MSYS2 UCRT64 Debug and Windows MSYS2 UCRT64 Release:

| Profile | Content hash | Metadata hash |
|---|---:|---:|
| Small | 8012015083033248816 | 1008415760837724474 |
| Medium | 15277443469925490286 | 2224479128646402 |
| Large | 3039205577542590012 | 719834451366165133 |

The seven-seed regression corpus reported a stable 399,902 ppm land fraction in every seed. It produced 3–8 total landmasses, 2–5 major continents, 1–3 islands, 0–1 fragments, 2–6 mountain belts, and 2–74 mountain samples. Elevation ranged from 0 to 10,341 integer macro-elevation units. Per-seed drainage terminal counts ranged from 165–214 ocean outlets, 51–62 boundary outlets and 61–90 closed basins. The corpus also observed 0–1 overlapping continent-envelope pairs per seed, confirming that MacroContinentSummary envelopes are not hierarchy sibling bounds.

The regression CSV and all twelve benchmark reports are uploaded as CI artifacts. The runner also enforces golden content and metadata hashes for all three benchmark profiles.

## 10. Ruff scope

The final working-branch tree contains no Python .py or .pyi files, no pyproject.toml, and no Ruff configuration. No Python helper or tooling file was added. Ruff was therefore not run; C++ sources were not passed to Ruff.

## 11. Acceptance status

Stage 5 acceptance criteria are met on the working branch. The canonical roadmap and architecture reference documents on docs/foundation were read as references and were not modified; all implementation and acceptance documentation changes remain on feature/procedural-generation-core.

## 12. Scope boundaries and remaining caveats

- No direct benchmark was run on the user's 4 GiB target hardware; the 256 MiB ceiling and CI measurements are the verified proxy.
- Wall-clock benchmark values are reported but are not hard-gated because CI runner timing variance has not been characterized.
- Macro-continent summaries are sample AABB envelopes and may overlap; they are not exact polygon geometry or World Foundation hierarchy records.
- Climate, biome, ecology, resources, settlements, hydrodynamics, persistence, rendering, streaming and parallel generation remain explicitly out of scope.
