# Stage 5 — Macro Geography Implementation Contract

- Status: IN_PROGRESS — implementation and acceptance verification are not closed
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

## 9. Current limitations and non-acceptance

- The implementation is under active validation and this document is not an acceptance record.
- No Stage 5 benchmark baseline or measured peak-memory claim is asserted here.
- No cross-platform equality result is claimed until the same final commit passes Ubuntu and Windows golden-hash tests.
- No roadmap status change is authorized until every Stage 5 acceptance criterion is evidenced.
