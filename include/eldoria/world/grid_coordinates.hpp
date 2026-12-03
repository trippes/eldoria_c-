#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/core/numeric/checked_arithmetic.hpp"
#include "eldoria/world/geography_ids.hpp"

#include <cstdint>

namespace eldoria::world
{

/// Signed, world-local integer grid coordinate. This is an address space,
/// not a physical map projection or a claim that the world is geometrically flat.
struct GridPosition final
{
    std::int64_t x{0};
    std::int64_t y{0};
    [[nodiscard]] friend constexpr bool operator==(
        const GridPosition&, const GridPosition&) noexcept = default;
};

struct ChunkCoordinate final
{
    std::int64_t x{0};
    std::int64_t y{0};
    [[nodiscard]] friend constexpr bool operator==(
        const ChunkCoordinate&, const ChunkCoordinate&) noexcept = default;
};

struct LocalCoordinate final
{
    std::int64_t x{0};
    std::int64_t y{0};
    [[nodiscard]] friend constexpr bool operator==(
        const LocalCoordinate&, const LocalCoordinate&) noexcept = default;
};

/// Chunk dimensions are configuration, not a hard-coded global constant.
/// A world's dimensions must remain stable for the lifetime of its addresses.
struct ChunkDimensions final
{
    std::int64_t width{0};
    std::int64_t height{0};
    [[nodiscard]] constexpr bool valid() const noexcept
    { return width > 0 && height > 0; }
};

struct ChunkAddress final
{
    WorldId world{};
    ChunkCoordinate coordinate{};
    [[nodiscard]] friend constexpr bool operator==(
        const ChunkAddress&, const ChunkAddress&) noexcept = default;
};

struct ChunkLocation final
{
    ChunkAddress address{};
    LocalCoordinate local{};
};

enum class ChunkDirection : std::uint8_t
{
    north, north_east, east, south_east, south, south_west, west, north_west
};

namespace detail
{
[[nodiscard]] constexpr std::int64_t floor_quotient(
    std::int64_t value, std::int64_t divisor) noexcept
{
    auto quotient = value / divisor;
    if (value % divisor < 0) --quotient;
    return quotient;
}

[[nodiscard]] constexpr std::int64_t floor_remainder(
    std::int64_t value, std::int64_t divisor) noexcept
{
    const auto remainder = value % divisor;
    return remainder < 0 ? remainder + divisor : remainder;
}

[[nodiscard]] inline bool checked_chunk_axis(
    std::int64_t chunk, std::int64_t local, std::int64_t dimension,
    std::int64_t& output) noexcept
{
    std::int64_t origin{0};
    if (core::numeric::try_multiply(chunk, dimension, origin))
        return core::numeric::try_add(origin, local, output);

    // For negative coordinates, floor division can make the mathematical chunk
    // origin one to (dimension-1) units below INT64_MIN. Re-associate the sum
    // without evaluating that unrepresentable intermediate value.
    if (chunk >= 0 || local == 0) return false;
    std::int64_t next_chunk{0};
    std::int64_t adjusted_origin{0};
    std::int64_t adjusted_local{0};
    return core::numeric::try_add(chunk, std::int64_t{1}, next_chunk)
        && core::numeric::try_multiply(next_chunk, dimension, adjusted_origin)
        && core::numeric::try_subtract(local, dimension, adjusted_local)
        && core::numeric::try_add(adjusted_origin, adjusted_local, output);
}
} // namespace detail

[[nodiscard]] inline core::Result<ChunkLocation> to_chunk_location(
    WorldId world, GridPosition position, ChunkDimensions dimensions)
{
    if (!world)
        return core::Result<ChunkLocation>::failure({
            core::ErrorCode::invalid_argument, "WorldId zero is invalid"});
    if (!dimensions.valid())
        return core::Result<ChunkLocation>::failure({
            core::ErrorCode::invalid_argument, "Chunk dimensions must be positive"});

    return core::Result<ChunkLocation>::success({
        {world, {
            detail::floor_quotient(position.x, dimensions.width),
            detail::floor_quotient(position.y, dimensions.height)}},
        {detail::floor_remainder(position.x, dimensions.width),
         detail::floor_remainder(position.y, dimensions.height)}});
}

[[nodiscard]] inline core::Result<GridPosition> to_grid_position(
    const ChunkLocation& location, ChunkDimensions dimensions)
{
    if (!location.address.world)
        return core::Result<GridPosition>::failure({
            core::ErrorCode::invalid_argument, "WorldId zero is invalid"});
    if (!dimensions.valid())
        return core::Result<GridPosition>::failure({
            core::ErrorCode::invalid_argument, "Chunk dimensions must be positive"});
    if (location.local.x < 0 || location.local.y < 0
        || location.local.x >= dimensions.width
        || location.local.y >= dimensions.height)
        return core::Result<GridPosition>::failure({
            core::ErrorCode::out_of_range, "Local coordinate is outside its chunk"});

    GridPosition result{};
    if (!detail::checked_chunk_axis(location.address.coordinate.x,
            location.local.x, dimensions.width, result.x)
        || !detail::checked_chunk_axis(location.address.coordinate.y,
            location.local.y, dimensions.height, result.y))
        return core::Result<GridPosition>::failure({
            core::ErrorCode::overflow, "Chunk-to-grid coordinate conversion overflow"});
    return core::Result<GridPosition>::success(result);
}

[[nodiscard]] inline core::Result<ChunkAddress> neighbor_chunk(
    ChunkAddress address, ChunkDirection direction)
{
    if (!address.world)
        return core::Result<ChunkAddress>::failure({
            core::ErrorCode::invalid_argument, "WorldId zero is invalid"});

    std::int64_t dx{0};
    std::int64_t dy{0};
    switch (direction)
    {
    case ChunkDirection::north: dy = -1; break;
    case ChunkDirection::north_east: dx = 1; dy = -1; break;
    case ChunkDirection::east: dx = 1; break;
    case ChunkDirection::south_east: dx = 1; dy = 1; break;
    case ChunkDirection::south: dy = 1; break;
    case ChunkDirection::south_west: dx = -1; dy = 1; break;
    case ChunkDirection::west: dx = -1; break;
    case ChunkDirection::north_west: dx = -1; dy = -1; break;
    default:
        return core::Result<ChunkAddress>::failure({
            core::ErrorCode::invalid_argument, "Unknown chunk direction"});
    }

    auto x = address.coordinate.x;
    auto y = address.coordinate.y;
    if (!core::numeric::try_add(x, dx, x)
        || !core::numeric::try_add(y, dy, y))
        return core::Result<ChunkAddress>::failure({
            core::ErrorCode::overflow, "Neighbor chunk coordinate overflow"});
    address.coordinate = {x, y};
    return core::Result<ChunkAddress>::success(address);
}

} // namespace eldoria::world
