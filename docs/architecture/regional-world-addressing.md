# Regional World Coordinates and Addressing

## Purpose

This document defines the first world-local grid addressing contract for the regional hierarchy:

`World → Continent → GeographicRegion → LocalArea → Chunk → Cell/Entity`

It provides identity types, integer grid coordinates, chunk/local conversion, neighbor lookup, and rectangular boundary contracts. It does not generate geography or define terrain.

## Identity

`WorldId`, `ContinentId`, `GeographicRegionId`, `LocalAreaId`, and `ChunkId` are distinct `core::StrongId` aliases. Zero remains invalid. Identity is separate from location: moving an entity or changing its bounds does not inherently change its ID.

The parent chain is represented by explicit parent IDs in the owning World Foundation records. This addressing layer does not allocate IDs or own a registry.

## Coordinate model

`GridPosition` is a signed 64-bit, world-local integer address. It is a discrete addressing space, not a physical projection and does not decide whether the represented world is planar, spherical, or uses another geographic model. Any future physical/geographic projection must translate to and from this grid through an explicit adapter.

X increases eastward and Y increases southward for the grid neighbor convention. Negative coordinates are valid.

`ChunkDimensions` is positive width and height supplied by the world configuration. No global chunk size is hard-coded. These dimensions must remain stable for all addresses within a world definition; changing them changes the interpretation of every chunk coordinate.

Chunk conversion uses mathematical floor division, not truncation toward zero. Each `ChunkLocation` contains a world-qualified `ChunkAddress` and a non-negative local coordinate in the half-open range `[0,width) × [0,height)`. Conversion back to grid coordinates is checked for overflow.

## Neighbors

Eight directions are defined in a stable enum order: north, north-east, east, south-east, south, south-west, west, north-west. Neighbor lookup preserves the WorldId and reports overflow rather than wrapping at signed limits. It does not imply that a neighbor is inside a finite world boundary; world-boundary policy belongs to the owning world definition.

## Bounds and boundaries

`GridBounds` is an axis-aligned, half-open rectangle: minimum inclusive, maximum exclusive. Width and height must be positive. Adjacent rectangles may share an edge while remaining non-overlapping. `contains`, `overlaps`, and `shares_edge_with` provide deterministic geometric predicates.

`validate_child_bounds` verifies non-zero parent/child IDs and full containment of child bounds by parent bounds. Sibling overlap policy and polygonal/coastline boundaries are intentionally outside this first grid-addressing contract.

## Layering and error handling

The public target `eldoria::world` depends only on `eldoria::core`. The implementation is platform- and renderer-independent. Invalid IDs/dimensions/bounds return `core::Result` failures; arithmetic overflow is reported as `ErrorCode::overflow`.

## Explicit non-goals

- Procedural continent, region, terrain, or biome generation
- Geographic projection, globe topology, coastlines, and polygon geometry
- Chunk streaming, loading/unloading, or persistence
- Entity placement and simulation behavior
- Renderer or debug visualization
