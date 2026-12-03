#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/world/grid_bounds.hpp"

namespace eldoria::world
{

/// Named semantic contract for the finite, addressable world rectangle.
using WorldBounds = GridBounds;

/// Finite addressable extent and stable chunk configuration for one world.
/// World edges align to chunk boundaries; bounds remain minimum-inclusive,
/// maximum-exclusive.
struct WorldDefinition final
{
    WorldId id{};
    WorldBounds bounds{};
    ChunkDimensions chunk_dimensions{};
};

template <typename Id, typename ParentId>
struct ChildGeographyRecord final
{
    Id id{};
    ParentId parent_id{};
    GridBounds bounds{};
};

using ContinentRecord = ChildGeographyRecord<ContinentId, WorldId>;
using GeographicRegionRecord =
    ChildGeographyRecord<GeographicRegionId, ContinentId>;
using LocalAreaRecord = ChildGeographyRecord<LocalAreaId, GeographicRegionId>;

/// Chunk identity, ownership and address are separate concepts.
/// Its covered cells are determined by its address and the owning world's
/// stable ChunkDimensions; bounds are not duplicated in the record.
struct ChunkRecord final
{
    ChunkId id{};
    LocalAreaId parent_id{};
    ChunkAddress address{};
};

[[nodiscard]] inline core::Result<void> validate_world_definition(
    const WorldDefinition& world)
{
    if (!world.id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "WorldId zero is invalid"});
    if (!world.bounds.valid())
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "World bounds must be valid"});
    if (!world.chunk_dimensions.valid())
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "World chunk dimensions must be positive"});

    const auto dimensions = world.chunk_dimensions;
    if (world.bounds.min.x % dimensions.width != 0
        || world.bounds.min.y % dimensions.height != 0
        || world.bounds.max.x % dimensions.width != 0
        || world.bounds.max.y % dimensions.height != 0)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument,
            "World bounds must align to chunk dimensions"});
    return core::Result<void>::success();
}

/// Validates a child's explicit parent link and its geometric containment.
/// The caller supplies the actual parent record; this function does not
/// imply or create a global registry.
template <typename ParentId, typename Child>
[[nodiscard]] inline core::Result<void> validate_child_record(
    ParentId parent_id, const GridBounds& parent_bounds, const Child& child)
{
    if (!parent_id || !child.id || !child.parent_id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "Geographic IDs must be non-zero"});
    if (child.parent_id != parent_id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "Child record references a different parent"});
    return validate_child_bounds(
        parent_id, parent_bounds, child.id, child.bounds);
}

/// Siblings must belong to the same parent and must not overlap.
/// Edge-sharing is valid under the half-open bounds convention.
template <typename ParentId, typename Id>
[[nodiscard]] inline core::Result<void> validate_sibling_bounds(
    ParentId lhs_parent, Id lhs_id, const GridBounds& lhs_bounds,
    ParentId rhs_parent, Id rhs_id, const GridBounds& rhs_bounds)
{
    if (!lhs_parent || !rhs_parent || !lhs_id || !rhs_id
        || lhs_parent != rhs_parent || lhs_id == rhs_id
        || !lhs_bounds.valid() || !rhs_bounds.valid())
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument,
            "Sibling records must have valid distinct IDs and the same parent"});
    if (lhs_bounds.overlaps(rhs_bounds))
        return core::Result<void>::failure({
            core::ErrorCode::invalid_state, "Sibling geographic bounds must not overlap"});
    return core::Result<void>::success();
}

/// Validates a chunk's identity, LocalArea ownership and world-qualified
/// address. LocalArea bounds align to chunk boundaries so a chunk cannot be
/// split between two LocalAreas.
[[nodiscard]] inline core::Result<void> validate_chunk_record(
    const WorldDefinition& world, const LocalAreaRecord& parent,
    const ChunkRecord& chunk)
{
    const auto world_valid = validate_world_definition(world);
    if (!world_valid) return world_valid;

    if (!parent.id || !parent.parent_id || !chunk.id || !chunk.parent_id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "Geographic IDs must be non-zero"});
    if (chunk.parent_id != parent.id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "Chunk references a different LocalArea"});
    if (chunk.address.world != world.id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "Chunk address belongs to a different world"});
    if (!parent.bounds.valid() || !world.bounds.contains_bounds(parent.bounds))
        return core::Result<void>::failure({
            core::ErrorCode::out_of_range,
            "LocalArea bounds must be contained by the world bounds"});

    const auto dimensions = world.chunk_dimensions;
    if (parent.bounds.min.x % dimensions.width != 0
        || parent.bounds.min.y % dimensions.height != 0
        || parent.bounds.max.x % dimensions.width != 0
        || parent.bounds.max.y % dimensions.height != 0)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument,
            "LocalArea bounds must align to world chunk dimensions"});

    const auto first_x = detail::floor_quotient(
        parent.bounds.min.x, dimensions.width);
    const auto first_y = detail::floor_quotient(
        parent.bounds.min.y, dimensions.height);
    const auto last_x = detail::floor_quotient(
        parent.bounds.max.x - 1, dimensions.width);
    const auto last_y = detail::floor_quotient(
        parent.bounds.max.y - 1, dimensions.height);

    if (chunk.address.coordinate.x < first_x
        || chunk.address.coordinate.x > last_x
        || chunk.address.coordinate.y < first_y
        || chunk.address.coordinate.y > last_y)
        return core::Result<void>::failure({
            core::ErrorCode::out_of_range,
            "Chunk address is outside its parent LocalArea"});
    return core::Result<void>::success();
}

/// World-aware neighbor lookup rejects neighbors beyond finite world edges.
[[nodiscard]] inline core::Result<ChunkAddress> neighbor_chunk(
    const WorldDefinition& world, ChunkAddress address, ChunkDirection direction)
{
    const auto world_valid = validate_world_definition(world);
    if (!world_valid)
        return core::Result<ChunkAddress>::failure(world_valid.error());
    if (address.world != world.id)
        return core::Result<ChunkAddress>::failure({
            core::ErrorCode::invalid_argument, "Chunk address belongs to a different world"});

    const auto dimensions = world.chunk_dimensions;
    const auto first_x = detail::floor_quotient(world.bounds.min.x, dimensions.width);
    const auto first_y = detail::floor_quotient(world.bounds.min.y, dimensions.height);
    const auto last_x = detail::floor_quotient(
        world.bounds.max.x - 1, dimensions.width);
    const auto last_y = detail::floor_quotient(
        world.bounds.max.y - 1, dimensions.height);

    const auto source = address.coordinate;
    if (source.x < first_x || source.x > last_x
        || source.y < first_y || source.y > last_y)
        return core::Result<ChunkAddress>::failure({
            core::ErrorCode::out_of_range, "Source chunk is outside world bounds"});

    const auto neighbor = neighbor_chunk(address, direction);
    if (!neighbor) return neighbor;
    const auto coordinate = neighbor.value().coordinate;
    if (coordinate.x < first_x || coordinate.x > last_x
        || coordinate.y < first_y || coordinate.y > last_y)
        return core::Result<ChunkAddress>::failure({
            core::ErrorCode::out_of_range, "Neighbor chunk is outside world bounds"});
    return neighbor;
}

} // namespace eldoria::world
