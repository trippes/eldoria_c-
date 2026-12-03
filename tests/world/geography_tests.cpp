#include "eldoria/world/geography_ids.hpp"
#include "eldoria/world/grid_bounds.hpp"
#include "eldoria/world/grid_coordinates.hpp"
#include "eldoria/world/geography_records.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <type_traits>

using namespace eldoria::world;

TEST_CASE("Geographic identifiers are distinct strong IDs")
{
    STATIC_REQUIRE(!std::is_same_v<WorldId, ContinentId>);
    STATIC_REQUIRE(!std::is_same_v<ContinentId, GeographicRegionId>);
    STATIC_REQUIRE(!std::is_same_v<GeographicRegionId, LocalAreaId>);
    STATIC_REQUIRE(!std::is_same_v<LocalAreaId, ChunkId>);
    STATIC_REQUIRE(!std::is_convertible_v<WorldId, ContinentId>);
    REQUIRE_FALSE(static_cast<bool>(WorldId{}));
    REQUIRE(static_cast<bool>(WorldId{1}));
}

TEST_CASE("Grid coordinates map to chunks using floor division for negatives")
{
    constexpr ChunkDimensions dimensions{16, 8};
    const auto negative = to_chunk_location(WorldId{7}, {-1, -9}, dimensions);
    REQUIRE(negative);
    REQUIRE((negative.value().address.coordinate == ChunkCoordinate{-1, -2}));
    REQUIRE((negative.value().local == LocalCoordinate{15, 7}));

    const auto positive = to_chunk_location(WorldId{7}, {16, 8}, dimensions);
    REQUIRE(positive);
    REQUIRE((positive.value().address.coordinate == ChunkCoordinate{1, 1}));
    REQUIRE((positive.value().local == LocalCoordinate{0, 0}));
}

TEST_CASE("Chunk and local coordinates round-trip at signed limits")
{
    constexpr ChunkDimensions dimensions{17, 13};
    const GridPosition input{std::numeric_limits<std::int64_t>::min(),
        std::numeric_limits<std::int64_t>::max()};
    const auto split = to_chunk_location(WorldId{3}, input, dimensions);
    REQUIRE(split);
    const auto restored = to_grid_position(split.value(), dimensions);
    REQUIRE(restored);
    REQUIRE(restored.value() == input);
}

TEST_CASE("Chunk conversion rejects invalid IDs, dimensions and local addresses")
{
    REQUIRE_FALSE(to_chunk_location(WorldId{}, {0, 0}, {16, 16}));
    REQUIRE_FALSE(to_chunk_location(WorldId{1}, {0, 0}, {0, 16}));
    REQUIRE_FALSE(to_grid_position(
        {{WorldId{1}, {0, 0}}, {-1, 0}}, {16, 16}));
    REQUIRE_FALSE(to_grid_position(
        {{WorldId{1}, {0, 0}}, {16, 0}}, {16, 16}));
}

TEST_CASE("Chunk neighbors are deterministic and preserve world identity")
{
    const ChunkAddress center{WorldId{9}, {4, -2}};
    const auto north = neighbor_chunk(center, ChunkDirection::north);
    const auto south_west = neighbor_chunk(center, ChunkDirection::south_west);
    REQUIRE(north);
    REQUIRE((north.value() == ChunkAddress{WorldId{9}, {4, -3}}));
    REQUIRE(south_west);
    REQUIRE((south_west.value() == ChunkAddress{WorldId{9}, {3, -1}}));

    const auto overflow = neighbor_chunk(
        {WorldId{9}, {std::numeric_limits<std::int64_t>::max(), 0}},
        ChunkDirection::east);
    REQUIRE_FALSE(overflow);
    REQUIRE(overflow.error().code == eldoria::core::ErrorCode::overflow);
}

TEST_CASE("Half-open geographic bounds contain children and share edges consistently")
{
    const auto parent = GridBounds::create({-10, -10}, {10, 10});
    const auto left = GridBounds::create({-10, -10}, {0, 10});
    const auto right = GridBounds::create({0, -10}, {10, 10});
    REQUIRE(parent);
    REQUIRE(left);
    REQUIRE(right);
    REQUIRE(parent.value().contains_point(GridPosition{-10, -10}));
    REQUIRE_FALSE(parent.value().contains_point(GridPosition{10, 0}));
    REQUIRE(parent.value().contains_bounds(left.value()));
    REQUIRE(left.value().shares_edge_with(right.value()));
    REQUIRE_FALSE(left.value().overlaps(right.value()));
    REQUIRE(validate_child_bounds(
        WorldId{1}, parent.value(), ContinentId{2}, left.value()));
    REQUIRE_FALSE(validate_child_bounds(
        WorldId{1}, left.value(), ContinentId{2}, parent.value()));
    REQUIRE_FALSE(GridBounds::create({0, 0}, {0, 10}));
}


TEST_CASE("Geographic records enforce explicit parent links through the hierarchy")
{
    const WorldDefinition world{
        WorldId{1}, {{-32, -16}, {32, 16}}, {16, 8}};
    const ContinentRecord continent{
        ContinentId{2}, WorldId{1}, {{-16, -8}, {16, 8}}};
    const GeographicRegionRecord region{
        GeographicRegionId{3}, ContinentId{2}, {{-16, -8}, {16, 8}}};
    const LocalAreaRecord local_area{
        LocalAreaId{4}, GeographicRegionId{3}, {{-16, -8}, {16, 8}}};

    REQUIRE(validate_world_definition(world));
    REQUIRE(validate_child_record(world.id, world.bounds, continent));
    REQUIRE(validate_child_record(continent.id, continent.bounds, region));
    REQUIRE(validate_child_record(region.id, region.bounds, local_area));

    auto wrong_parent = region;
    wrong_parent.parent_id = ContinentId{99};
    REQUIRE_FALSE(validate_child_record(continent.id, continent.bounds, wrong_parent));

    auto outside = continent;
    outside.bounds = {{-48, -8}, {-16, 8}};
    REQUIRE_FALSE(validate_child_record(world.id, world.bounds, outside));
}

TEST_CASE("World bounds are finite, chunk-aligned and reject out-of-world neighbors")
{
    const WorldDefinition world{
        WorldId{7}, {{-32, -16}, {32, 16}}, {16, 8}};
    REQUIRE(validate_world_definition(world));

    const auto inside = neighbor_chunk(
        world, {WorldId{7}, {1, 0}}, ChunkDirection::west);
    REQUIRE(inside);
    REQUIRE((inside.value() == ChunkAddress{WorldId{7}, {0, 0}}));

    const auto outside = neighbor_chunk(
        world, {WorldId{7}, {1, 0}}, ChunkDirection::east);
    REQUIRE_FALSE(outside);
    REQUIRE(outside.error().code == eldoria::core::ErrorCode::out_of_range);

    REQUIRE_FALSE(neighbor_chunk(
        world, {WorldId{8}, {0, 0}}, ChunkDirection::north));
    const auto outside_source = neighbor_chunk(
        world, {WorldId{7}, {2, 0}}, ChunkDirection::west);
    REQUIRE_FALSE(outside_source);
    REQUIRE(outside_source.error().code == eldoria::core::ErrorCode::out_of_range);

    const WorldDefinition misaligned{
        WorldId{9}, {{-31, -16}, {32, 16}}, {16, 8}};
    REQUIRE_FALSE(validate_world_definition(misaligned));
}

TEST_CASE("Chunk records require the correct world, parent and in-range address")
{
    const WorldDefinition world{
        WorldId{1}, {{-32, -16}, {32, 16}}, {16, 8}};
    const LocalAreaRecord local_area{
        LocalAreaId{4}, GeographicRegionId{3}, {{-16, -8}, {16, 8}}};
    const ChunkRecord valid{
        ChunkId{5}, LocalAreaId{4}, {WorldId{1}, {0, 0}}};
    REQUIRE(validate_chunk_record(world, local_area, valid));

    const ChunkRecord wrong_parent{
        ChunkId{6}, LocalAreaId{99}, {WorldId{1}, {0, 0}}};
    REQUIRE_FALSE(validate_chunk_record(world, local_area, wrong_parent));

    const ChunkRecord wrong_world{
        ChunkId{7}, LocalAreaId{4}, {WorldId{2}, {0, 0}}};
    REQUIRE_FALSE(validate_chunk_record(world, local_area, wrong_world));

    const ChunkRecord outside{
        ChunkId{8}, LocalAreaId{4}, {WorldId{1}, {2, 0}}};
    REQUIRE_FALSE(validate_chunk_record(world, local_area, outside));

    const LocalAreaRecord unaligned{
        LocalAreaId{9}, GeographicRegionId{3}, {{-15, -8}, {16, 8}}};
    REQUIRE_FALSE(validate_chunk_record(
        world, unaligned, {ChunkId{10}, LocalAreaId{9}, {WorldId{1}, {0, 0}}}));
}

TEST_CASE("Sibling geographic bounds may share edges but cannot overlap")
{
    const GridBounds west{{-16, -8}, {0, 8}};
    const GridBounds east{{0, -8}, {16, 8}};
    const GridBounds overlapping{{-8, -8}, {8, 8}};

    REQUIRE(validate_sibling_bounds(
        GeographicRegionId{3}, LocalAreaId{4}, west,
        GeographicRegionId{3}, LocalAreaId{5}, east));
    REQUIRE_FALSE(validate_sibling_bounds(
        GeographicRegionId{3}, LocalAreaId{4}, west,
        GeographicRegionId{3}, LocalAreaId{5}, overlapping));
    REQUIRE_FALSE(validate_sibling_bounds(
        GeographicRegionId{3}, LocalAreaId{4}, west,
        GeographicRegionId{8}, LocalAreaId{5}, east));
}
