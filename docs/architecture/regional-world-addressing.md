# Regional World Coordinates and Addressing

## Purpose

This document defines the world-local grid addressing and geographic ownership contracts for:

`World → Continent → GeographicRegion → LocalArea → Chunk → Cell/Entity`

It provides strongly typed identities, explicit parent links, finite world address bounds, integer grid coordinates, chunk/local conversion, world-aware neighbor lookup, and rectangular boundary validation. It does not generate geography or define physical terrain.

## Identity and records

`WorldId`, `ContinentId`, `GeographicRegionId`, `LocalAreaId`, and `ChunkId` are distinct `core::StrongId` aliases. Zero remains invalid. Identity is separate from location: changing bounds or an address does not inherently change an entity's ID.

`WorldDefinition` is the root record. It contains the `WorldId`, finite `WorldBounds`, and stable `ChunkDimensions`. It has no parent.

Each child record stores exactly one direct parent ID:
- `ContinentRecord` → `WorldId`
- `GeographicRegionRecord` → `ContinentId`
- `LocalAreaRecord` → `GeographicRegionId`
- `ChunkRecord` → `LocalAreaId`

The record types do not own a registry, allocate IDs, or resolve arbitrary IDs. The owning World Foundation repository/container is responsible for storing records and resolving parent references. At insertion or update boundaries, the caller supplies the actual parent record to `validate_child_record`; the function checks non-zero IDs, exact parent identity, valid bounds, and full geometric containment. The complete ancestry is validated one direct link at a time.

Chunk identity and address remain distinct. `ChunkRecord` contains a `ChunkId`, its `LocalAreaId`, and a world-qualified `ChunkAddress`. The address is interpreted using the owning world's stable chunk dimensions.

## World bounds and finite edge policy

`WorldBounds` is the named semantic alias of `GridBounds`. It defines the finite addressable extent of a World Definition, not the physical shape of a planet, coastline, or landmass.

Bounds are axis-aligned and half-open: minimum inclusive, maximum exclusive. World bounds must be valid and aligned to the world's positive chunk width and height. This makes the addressable world edge coincide with a chunk edge.

The world-aware `neighbor_chunk(world, address, direction)` overload first validates the world definition and world identity, then rejects both an out-of-world source address and a neighbor outside the finite addressable chunk range with `ErrorCode::out_of_range`. It never wraps to the opposite edge. The lower-level world-qualified neighbor function remains available for coordinate arithmetic that is not constrained by a finite World Definition; it checks signed integer overflow only.

A future world topology may introduce wrapping or another edge transition only through an explicit, separately reviewed contract. Physical projection and topology are not inferred from `WorldBounds`.

## Coordinate model

`GridPosition` is a signed 64-bit, world-local integer address. It is a discrete addressing space, not a physical projection and does not decide whether the represented world is planar, spherical, or uses another geographic model. Any future physical/geographic projection must translate to and from this grid through an explicit adapter.

X increases eastward and Y increases southward for the grid neighbor convention. Negative coordinates are valid.

`ChunkDimensions` is positive width and height supplied by the world configuration. No global chunk size is hard-coded. These dimensions must remain stable for all addresses within a world definition; changing them changes the interpretation of every chunk coordinate.

Chunk conversion uses mathematical floor division, not truncation toward zero. Each `ChunkLocation` contains a world-qualified `ChunkAddress` and a non-negative local coordinate in the half-open range `[0,width) × [0,height)`. Conversion back to grid coordinates is checked for overflow.

## Hierarchical bounds and sibling rules

Every non-root geographic record has one direct parent ID and a `GridBounds`. Its bounds must be valid and fully contained by its parent's bounds.

Siblings must reference the same parent, have distinct non-zero IDs, and must not overlap. Under half-open bounds, siblings may share an edge without overlapping. `validate_sibling_bounds` enforces this pairwise rule; the owning container must apply it against existing siblings when inserting or changing a record.

`LocalArea` bounds must align to the owning world's chunk dimensions. This is an intentional ownership rule: a chunk belongs to exactly one LocalArea and cannot be split across LocalAreas. A `ChunkRecord` is valid only when its parent ID matches the supplied LocalArea, its address references the supplied World Definition, and its chunk coordinate lies inside that LocalArea's chunk-aligned bounds.

The validators do not provide a global uniqueness index, sibling collection, automatic parent lookup, or transactional mutation. Those responsibilities belong to the owning World Foundation storage layer.

## Layering and error handling

The public target `eldoria::world` depends on Core only. The implementation is platform- and renderer-independent. Invalid IDs, mismatched parents, invalid dimensions, and misaligned bounds return `core::Result` failures. Out-of-world addresses and child bounds outside a parent return `ErrorCode::out_of_range`; arithmetic overflow remains `ErrorCode::overflow`.

## Explicit non-goals

- Procedural continent, region, terrain, or biome generation
- Geographic projection, globe topology, coastlines, and polygon geometry
- Global identity allocation or a world-record registry
- Chunk streaming, loading/unloading, or persistence
- Entity placement and simulation behavior
- Renderer or debug visualization
