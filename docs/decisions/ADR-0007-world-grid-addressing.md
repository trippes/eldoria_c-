# ADR-0007: World-Local Grid Addressing

- Status: Accepted
- Date: 2026-12-03
- Scope: Stage 3 — Regional world coordinates and addressing

## Context

ADR-0001 selected a hierarchical regional world model but left physical world geometry, projection, region boundaries, and chunk dimensions open. Stage 3 requires deterministic addressing and ownership contracts without prematurely choosing a physical world shape.

## Decisions

1. Geographic identity uses five distinct `core::StrongId` types: WorldId, ContinentId, GeographicRegionId, LocalAreaId, and ChunkId.
2. The first addressing contract uses signed 64-bit world-local integer grid coordinates. These coordinates are discrete addresses, not a physical map projection and do not assert a planar or spherical world.
3. X increases eastward and Y increases southward in the grid address convention. Negative grid coordinates are valid.
4. Chunk width and height are positive World Definition configuration values, not a hard-coded global constant. They remain stable for the interpretation of addresses in a given world definition.
5. Chunk conversion uses floor division so negative coordinates map consistently. Local coordinates are non-negative and bounded by the configured chunk dimensions.
6. Geographic rectangles use minimum-inclusive, maximum-exclusive bounds. Adjacent regions may share an edge without overlapping.
7. Eight-direction chunk neighbor lookup is deterministic, world-qualified, and checked for integer overflow.
8. `WorldDefinition` is the root ownership record. It contains a finite `WorldBounds` address extent and chunk dimensions. World bounds align to chunk dimensions. This is an address-space boundary, not a physical globe or coastline boundary.
9. ContinentRecord, GeographicRegionRecord, and LocalAreaRecord each carry exactly one direct parent ID and their own bounds. ChunkRecord carries ChunkId, LocalAreaId, and a world-qualified ChunkAddress. IDs are identities; addresses and bounds are locations.
10. Child validation checks the exact parent ID and full bounds containment. Sibling validation requires the same parent, distinct IDs, and non-overlapping bounds; shared edges are valid.
11. LocalArea bounds align to chunk dimensions. A chunk therefore belongs wholly to one LocalArea. World-aware neighbor lookup rejects an out-of-world source address and any neighbor outside WorldBounds with `ErrorCode::out_of_range`; it does not wrap.
12. Validators do not create a registry, allocate IDs, resolve parent IDs, or perform transactional storage. The owning World Foundation storage layer supplies actual parent records and applies pairwise sibling checks when records are inserted or updated.
13. The `eldoria::world` target depends on Core only. Physical projection, polygon boundaries, and procedural geography remain future design concerns.

## Consequences

- Addressing is deterministic and supports negative coordinates.
- The same chunk coordinate in two worlds is distinct because ChunkAddress includes WorldId.
- Parent-child ownership is explicit and can be checked at record boundaries without introducing a global registry.
- Finite world edges and LocalArea ownership cannot be crossed accidentally by a valid chunk record or world-aware neighbor query.
- Chunk dimensions and chunk-aligned bounds are part of a world's stable address interpretation.
- A later projection or topology can map physical geography into this address space through an explicit adapter.
- Global storage, ID allocation, persistence, and physical world geometry remain outside this contract.
