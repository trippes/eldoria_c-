# ADR-0007: World-Local Grid Addressing

- Status: Accepted
- Date: 2026-12-03
- Scope: Stage 3 — Regional world coordinates and addressing

## Context

ADR-0001 selected a hierarchical regional world model but left the physical world geometry, projection, region boundaries, and chunk dimensions open. Stage 3 requires a deterministic address space and boundary contract without prematurely choosing a physical world shape.

## Decision

1. Geographic identity uses five distinct `core::StrongId` types: WorldId, ContinentId, GeographicRegionId, LocalAreaId, and ChunkId.
2. The first addressing contract uses signed 64-bit world-local integer grid coordinates. These coordinates are discrete addresses, not a physical map projection and do not assert a planar or spherical world.
3. X increases eastward and Y increases southward in the grid address convention. Negative grid coordinates are valid.
4. Chunk width and height are positive world configuration values, not a hard-coded global constant. They must remain stable for the interpretation of addresses in a given world definition.
5. Chunk conversion uses floor division so negative coordinates map consistently. Local coordinates are non-negative and bounded by the configured chunk dimensions.
6. Geographic rectangles use minimum-inclusive, maximum-exclusive bounds. Adjacent regions may share an edge without overlapping.
7. Eight-direction chunk neighbor lookup is deterministic, world-qualified, and checked for integer overflow.
8. The `eldoria::world` target depends on Core only. Physical projection, polygon boundaries, and procedural geography remain future design concerns.

## Consequences

- Addressing is deterministic and supports negative coordinates.
- The same chunk coordinate in two worlds is distinct because ChunkAddress includes WorldId.
- Chunk dimensions can be selected per world without changing the generic Core math API.
- A later projection or topology can map physical geography into this address space through an explicit adapter.
- Finite world-edge behavior is owned by World Definition and is not inferred by neighbor lookup.
