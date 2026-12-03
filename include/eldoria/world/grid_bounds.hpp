#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/world/grid_coordinates.hpp"

namespace eldoria::world
{

/// Axis-aligned, half-open grid rectangle: [min, max).
/// Adjacent rectangles may share an edge without overlapping.
struct GridBounds final
{
    GridPosition min{};
    GridPosition max{};

    [[nodiscard]] constexpr bool valid() const noexcept
    { return min.x < max.x && min.y < max.y; }

    [[nodiscard]] static core::Result<GridBounds> create(
        GridPosition minimum, GridPosition maximum)
    {
        const GridBounds bounds{minimum, maximum};
        if (!bounds.valid())
            return core::Result<GridBounds>::failure({
                core::ErrorCode::invalid_argument,
                "Grid bounds must have positive width and height"});
        return core::Result<GridBounds>::success(bounds);
    }

    [[nodiscard]] constexpr bool contains_point(GridPosition point) const noexcept
    {
        return valid() && point.x >= min.x && point.y >= min.y
            && point.x < max.x && point.y < max.y;
    }

    [[nodiscard]] constexpr bool contains_bounds(const GridBounds& other) const noexcept
    {
        return valid() && other.valid()
            && other.min.x >= min.x && other.min.y >= min.y
            && other.max.x <= max.x && other.max.y <= max.y;
    }

    [[nodiscard]] constexpr bool overlaps(const GridBounds& other) const noexcept
    {
        return valid() && other.valid()
            && min.x < other.max.x && other.min.x < max.x
            && min.y < other.max.y && other.min.y < max.y;
    }

    [[nodiscard]] constexpr bool shares_edge_with(const GridBounds& other) const noexcept
    {
        if (!valid() || !other.valid()) return false;
        const bool vertical_edge =
            (max.x == other.min.x || other.max.x == min.x)
            && min.y < other.max.y && other.min.y < max.y;
        const bool horizontal_edge =
            (max.y == other.min.y || other.max.y == min.y)
            && min.x < other.max.x && other.min.x < max.x;
        return vertical_edge || horizontal_edge;
    }
};

template <typename ParentId, typename ChildId>
[[nodiscard]] inline core::Result<void> validate_child_bounds(
    ParentId parent_id, const GridBounds& parent_bounds,
    ChildId child_id, const GridBounds& child_bounds)
{
    if (!parent_id || !child_id)
        return core::Result<void>::failure({
            core::ErrorCode::invalid_argument, "Geographic IDs must be non-zero"});
    if (!parent_bounds.valid() || !child_bounds.valid()
        || !parent_bounds.contains_bounds(child_bounds))
        return core::Result<void>::failure({
            core::ErrorCode::out_of_range,
            "Child bounds must be valid and contained by parent bounds"});
    return core::Result<void>::success();
}

} // namespace eldoria::world
