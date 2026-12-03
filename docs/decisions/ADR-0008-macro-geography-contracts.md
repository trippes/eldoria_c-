# ADR-0008: Macro Geography Sampling, Landmasses, Drainage, Canonical Artifacts, and Budgets

- Status: Accepted, implemented, and verified — GY-05 complete
- Date: 2026-12-03
- Scope: GY-05 — Continents and Macro Geography
- Compatibility: Preserves GY-03 WorldBounds/grid contracts and GY-04 generation/RNG contracts

## Context

The GY-05 macro-geography plan identified five implementation decision areas in §14. This ADR records the decisions accepted before implementation; they were applied and verified as part of the completed GY-05 work. They do not redefine world addressing, chunk dimensions, the generation graph, or the seed derivation algorithm.

## Decisions

### 1. Macro sample resolution and WorldBounds mapping

1. Macro resolution is owned by a versioned MacroGeographyConfiguration, not by WorldDefinition, ChunkDimensions, or the renderer.
2. WorldBounds remains the finite, signed-64-bit, minimum-inclusive/maximum-exclusive address rectangle. Its edges are not moved or rescaled by macro sampling.
3. The macro field is a separate row-major rectangular sample lattice with explicit unsigned sample columns and rows. Each sample represents one deterministic partition of the world extent; samples are not chunks and do not allocate ChunkId or geographic hierarchy IDs.
4. The mapping is index-based and integer-only. For each axis, sample i covers the half-open interval whose boundaries are computed from the non-negative integer quotient/remainder partition of the corresponding world extent by the sample count. No floating-point coordinate or rounding mode participates in ownership. A sample's representative point is the lower integer midpoint of its covered interval. Empty intervals are invalid, so a sample count may not exceed the corresponding world extent.
5. The extent width/height must be representable in uint64_t using checked arithmetic. Cell count and every allocation-size multiplication must be checked before allocation. Invalid extents, zero dimensions, empty partitions, and configured sample-count/memory-limit violations return explicit diagnostics.
6. Physical units are intentionally unspecified. A future world-scale conversion must be a separate explicit contract.
7. Macro resolution is independent of chunk dimensions. A future tiled generator can consume sample-index ranges without changing this artifact's addressing semantics.

### 2. Land/sea and landmass classification

1. The initial configuration explicitly supplies target land fraction in integer parts-per-million, a requested major-landmass count range, a minimum major-landmass area, and a minimum island area. Values are validated against the sample count and each other; impossible combinations are rejected rather than silently repaired.
2. Land/sea generation uses its own versioned domain stream, stage5.land-sea.v1. Relief and mountain fields use distinct fixed domain keys in addition to the land/sea stream. Landmass classification and drainage are pure deterministic transforms and consume no RNG stream. Adding draws to one random domain cannot advance another.
3. Landmass connectivity uses four-neighbour adjacency (north, east, south, west). Diagonal contact alone does not connect landmasses. This is an explicit versioned topology choice.
4. Connected components are classified by sample area: at or above the configured major threshold is a major landmass; at or above the island threshold is an island; smaller components are fragments. The component scan is row-major and its traversal order is fixed.
5. Stable component ordering is descending area, then ascending minimum row-major sample index. Artifact-local landmass IDs are assigned sequentially in that order, starting at one; zero remains invalid. Major components receive the existing GY-03 `ContinentId` strong type, assigned sequentially in the same stable order and scoped by their parent WorldId. Each major component also produces one `MacroContinentSummary` containing sample count and the half-open axis-aligned envelope of its macro samples. The summary is deliberately not a World Foundation `ContinentRecord`: envelopes of disjoint irregular components can overlap, so they cannot safely be used as non-overlapping hierarchy sibling bounds. Future hierarchy records must use a separately validated spatial partition. Islands and fragments retain artifact-local landmass IDs and do not claim a `ContinentId`.
6. The requested major-landmass count is a profile constraint, not a promise that connected-component labeling alone can satisfy. Generation must validate the resulting count and return a diagnostic if it falls outside the configured range; it must not merge or delete components as an undocumented post-process.

### 3. Drainage and basin semantics

1. Each land sample stores one of: downstream_sample_index, ocean_outlet, or closed_basin_terminal. Sea samples are not drainage sources and have no downstream edge.
2. Downstream indices are row-major indices into the same sample lattice. A downstream edge must target an in-bounds land sample or a sea sample explicitly marked as an outlet. No coordinate wrapping is permitted.
3. The initial implementation uses deterministic four-neighbour local descent. Candidate land neighbours are ordered by (elevation, row-major sample index); a sample may point only to a strictly lower tuple. Equal-height flats therefore drain toward a lower row-major index, and a local minimum becomes a closed-basin terminal. This strict potential function proves that cycles cannot occur.
4. A land sample adjacent to sea selects the lowest-index adjacent sea sample as an ocean outlet. Otherwise, when boundary outlets are enabled, a land sample on the finite WorldBounds edge is a boundary outlet. These rules are evaluated before local descent and never wrap to the opposite edge.
5. Interior local minima not adjacent to an outlet are valid closed-basin terminals. Basin IDs are assigned by ascending (elevation, row-major index) order: downstream land targets are already assigned, ocean-connected drainage uses basin ID zero, and each closed/boundary terminal receives a stable non-zero ID. This is a deterministic local drainage graph, not a priority-flood depression-filling solver; priority flood remains a possible later algorithm version.
6. No rainfall, discharge, erosion, hydrodynamics, river width, or seasonal flow is calculated in GY-05.

### 4. Canonical artifact and hashes

1. Hash input is an explicitly serialized canonical byte stream, never sizeof(struct) or raw object memory.
2. Canonical integers are fixed-width unsigned/signed integers encoded little-endian. Boolean values are one byte (0 or 1); enums use documented fixed-width numeric codes; arrays are row-major and length-prefixed with fixed-width lengths.
3. The canonical content header contains a fixed magic value, artifact format version, and field-schema version. Every field is emitted in a documented order. Reserved fields are not emitted until assigned by a later format version.
4. The content hash covers only canonical geography content and its structural dimensions. A separate generation metadata hash covers WorldId, world bounds, seed, seed-derivation version, generator ID/version, configuration schema/version, and all generation parameters. This keeps content equality distinct from provenance identity.
5. Hash algorithm is 64-bit FNV-1a with a named/versioned identifier eldoria-macro-geography-fnv1a64-v1. It is a deterministic integrity/regression fingerprint, not a cryptographic authenticity guarantee.
6. Floating-point values are excluded from canonical artifacts. Elevation is stored as signed 32-bit macro-elevation units with zero fractional bits (one integer step per abstract macro-elevation unit); no physical distance scale is implied.
7. Cross-platform equality is tested against committed golden canonical byte/hash fixtures and by comparing Ubuntu and Windows CI outputs for identical inputs.

### 5. Performance and memory profiles

The benchmark profiles are fixed sample dimensions, independent of world chunk dimensions:

| Profile | Samples | Sample count |
|---|---:|---:|
| Small | 128 × 64 | 8,192 |
| Medium | 512 × 256 | 131,072 |
| Large | 2048 × 1024 | 2,097,152 |

1. Benchmarks record wall-clock duration, peak process memory where the platform provides a reliable measurement, final canonical artifact bytes, and sample count. Peak memory includes temporary buffers, not only the final artifact.
2. The accepted 2048 × 1024 profile measured 129.2–131.0 MB peak process memory across the four runner/configuration combinations. The benchmark enforces a 256 MiB peak-process-memory ceiling. No narrow hard wall-clock threshold is imposed because CI runner timing variance is not yet characterized; elapsed time is recorded for future regression analysis.
3. The large profile must be exercised on a documented low-memory configuration or a controlled memory-budget test. The 4 GiB target is a design constraint, not a claim that CI runners reproduce the user's hardware.
4. The implementation is single-threaded and must avoid full-size duplicate field copies. Streaming, tiled execution, and parallel execution remain out of scope, but no public artifact contract may require chunk-sized macro cells or global mutable RNG state.

## Consequences

- GY-05 samples are independent of the GY-03 chunk grid while remaining bounded by the same WorldBounds.
- GY-05 major landmasses reuse the existing World Foundation `ContinentId` strong type and add a macro-only `MacroContinentSummary`; island/fragment labels remain local to the macro artifact. Summary envelopes are not hierarchy sibling bounds.
- Drainage is a deterministic acyclic local-descent graph with explicit ocean, boundary, and closed-basin terminals; it is not a priority-flood depression-filling solver or hydrological simulation.
- Canonical hashes are stable across ABI, compiler, and host byte order when the canonical serializer is followed.
- Benchmark acceptance was based on measured baselines; the recorded performance claims are limited to the verified profiles and environments.

## Implementation verification — completed

- Checked extent/partition/index calculations and allocation-size overflow tests.
- Boundary, negative-coordinate, non-divisible partition, and sample-centre tests.
- Four-neighbour connectivity, deterministic component ordering, classification thresholds, and invalid-profile tests.
- Flat/equal-height, sea outlet, world-edge outlet, closed depression, and cycle-free drainage tests.
- Canonical byte fixtures, hash versioning, and cross-platform CI comparison.
- Small/medium/large benchmark reports including temporary-buffer peak memory.
