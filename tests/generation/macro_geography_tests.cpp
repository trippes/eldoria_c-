#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/generation/generation_context.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <fstream>
#include <string>
#include <vector>
#include <utility>

using namespace eldoria::generation;

namespace {
GenerationConfiguration generation_configuration(std::uint64_t seed = 0x123456789ABCDEF0ULL) {
    return {GenerationSeed{seed},
        {eldoria::world::WorldId{7U},
         {{-128, -64}, {128, 64}},
         {16, 8}},
        current_configuration_schema_version, "eldoria.stage5.tests", {1, 0, 0}};
}

MacroGeographyConfiguration macro_configuration() {
    MacroGeographyConfiguration config{};
    config.columns = 64U;
    config.rows = 32U;
    config.target_land_fraction_ppm = 400000U;
    config.minimum_major_landmasses = 2U;
    config.maximum_major_landmasses = 32U;
    config.minimum_major_landmass_samples = 32U;
    config.minimum_island_samples = 4U;
    config.elevation_amplitude = 10000U;
    config.mountain_threshold_ppm = 700000U;
    config.memory_budget_bytes = 16U * 1024U * 1024U;
    return config;
}
}

TEST_CASE("Macro sample partitions cover signed half-open WorldBounds exactly") {
    auto generation = generation_configuration();
    generation.world_definition.bounds = {{-128, -64}, {128, 64}};
    generation.world_definition.chunk_dimensions = {1, 1};
    auto config = macro_configuration();
    config.columns = 63U;
    config.rows = 31U;
    config.minimum_major_landmass_samples = 4U;

    const auto generated = generate_macro_geography(generation, config);
    if (!generated) FAIL(generated.error().message);
    REQUIRE(generated);
    const auto& geography = generated.value();
    const auto first = geography.sample_bounds(0U, 0U);
    const auto last = geography.sample_bounds(62U, 30U);
    if (!first) FAIL(first.error().message);
    REQUIRE(first);
    REQUIRE(last);
    REQUIRE(first.value().min == generation.world_definition.bounds.min);
    REQUIRE(last.value().max == generation.world_definition.bounds.max);
    REQUIRE_FALSE(geography.sample_bounds(63U, 0U));
    REQUIRE_FALSE(geography.sample_bounds(0U, 31U));

    for (std::uint32_t y = 0; y < geography.rows; ++y) {
        const auto left = geography.sample_bounds(0U, y);
        const auto right = geography.sample_bounds(geography.columns - 1U, y);
        REQUIRE(left);
        REQUIRE(right);
        REQUIRE(left.value().min.x == geography.world_bounds.min.x);
        REQUIRE(right.value().max.x == geography.world_bounds.max.x);
    }
    const auto center = geography.sample_center(17U, 9U);
    const auto cell = geography.sample_bounds(17U, 9U);
    REQUIRE(center);
    REQUIRE(cell);
    REQUIRE(cell.value().contains_point(center.value()));

    auto different_chunking = generation;
    different_chunking.world_definition.chunk_dimensions = {16, 8};
    const auto same_macro_world = generate_macro_geography(different_chunking, config);
    if (!same_macro_world) FAIL(same_macro_world.error().message);
    REQUIRE(same_macro_world);
    REQUIRE(same_macro_world.value().content_hash() == geography.content_hash());
    const auto same_cell = same_macro_world.value().sample_bounds(17U, 9U);
    REQUIRE(same_cell);
    REQUIRE(same_cell.value().min.x == cell.value().min.x);
    REQUIRE(same_cell.value().min.y == cell.value().min.y);
    REQUIRE(same_cell.value().max.x == cell.value().max.x);
    REQUIRE(same_cell.value().max.y == cell.value().max.y);
}

TEST_CASE("Macro partition arithmetic safely spans the full signed coordinate domain") {
    MacroGeography geography{};
    geography.world_bounds = {
        {std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::min()},
        {std::numeric_limits<std::int64_t>::max(), std::numeric_limits<std::int64_t>::max()}
    };
    geography.columns = 8U;
    geography.rows = 4U;
    const auto first = geography.sample_bounds(0U, 0U);
    const auto last = geography.sample_bounds(7U, 3U);
    REQUIRE(first);
    REQUIRE(last);
    REQUIRE(first.value().min.x == std::numeric_limits<std::int64_t>::min());
    REQUIRE(first.value().min.y == std::numeric_limits<std::int64_t>::min());
    REQUIRE(last.value().max.x == std::numeric_limits<std::int64_t>::max());
    REQUIRE(last.value().max.y == std::numeric_limits<std::int64_t>::max());
}

TEST_CASE("Macro geography rejects invalid dimensions, empty partitions, and unsafe budgets") {
    const auto world = generation_configuration().world_definition;
    auto config = macro_configuration();
    config.columns = 0U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.columns = 257U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.memory_budget_bytes = 1U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.target_land_fraction_ppm = 1000000U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.minimum_major_landmasses = 0U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.minimum_major_landmass_samples = config.minimum_island_samples - 1U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.minimum_major_landmass_samples = 1000U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));

    config = macro_configuration();
    config.schema_version = 99U;
    REQUIRE_FALSE(validate_macro_geography_configuration(world, config));
}

TEST_CASE("Canonical geography hash matches a fixed little-endian golden fixture") {
    MacroGeography geography{};
    geography.world_id = eldoria::world::WorldId{7U};
    geography.world_bounds = {{-1, 0}, {1, 1}};
    geography.columns = 2U;
    geography.rows = 1U;
    geography.continents = {
        {eldoria::world::ContinentId{1U}, 1U, {{-1, 0}, {1, 1}}}
    };
    geography.samples = {
        {1U, eldoria::world::ContinentId{1U}, 0U, 0U, 123, 1U,
            LandmassKind::major, DrainageTerminal::ocean_outlet, true, false},
        {0U, {}, 0U, 0U, -1, no_downstream_sample,
            LandmassKind::fragment, DrainageTerminal::none, false, false}
    };
    REQUIRE(geography.content_hash() == 0xF0CF30D1C30BBEE7ULL);
}

TEST_CASE("Generated geography and metadata hashes match the cross-platform golden seed") {
    GenerationConfiguration generation{
        GenerationSeed{0x123456789ABCDEF0ULL},
        {eldoria::world::WorldId{1U}, {{0, 0}, {128, 64}}, {1, 1}},
        current_configuration_schema_version, "eldoria.stage5.benchmark", {1, 0, 0}
    };
    MacroGeographyConfiguration config{};
    config.columns = 128U;
    config.rows = 64U;
    config.target_land_fraction_ppm = 400000U;
    config.minimum_major_landmasses = 2U;
    config.maximum_major_landmasses = 128U;
    config.minimum_major_landmass_samples = 128U;
    config.minimum_island_samples = 4U;
    config.elevation_amplitude = 100000U;
    config.mountain_threshold_ppm = 700000U;
    config.memory_budget_bytes = 256U * 1024U * 1024U;
    const auto generated = generate_macro_geography(generation, config);
    if (!generated) FAIL(generated.error().message);
    REQUIRE(generated);
    REQUIRE(generated.value().content_hash() == 8012015083033248816ULL);
    REQUIRE(generated.value().metadata_hash(generation, config) == 1008415760837724474ULL);

    auto other_world = generation;
    other_world.world_definition.id = eldoria::world::WorldId{2U};
    const auto same_content = generate_macro_geography(other_world, config);
    if (!same_content) FAIL(same_content.error().message);
    REQUIRE(same_content);
    REQUIRE(same_content.value().content_hash() == generated.value().content_hash());
    REQUIRE(same_content.value().metadata_hash(other_world, config)
        != generated.value().metadata_hash(generation, config));
}

TEST_CASE("Macro geography generation is deterministic and hashes canonical fields") {
    const auto generation = generation_configuration();
    const auto config = macro_configuration();
    const auto first = generate_macro_geography(generation, config);
    const auto second = generate_macro_geography(generation, config);
    if (!first) FAIL(first.error().message);
    REQUIRE(first);
    if (!second) FAIL(second.error().message);
    REQUIRE(second);
    REQUIRE(first.value().validate());
    REQUIRE(second.value().validate());
    REQUIRE(first.value().content_hash() == second.value().content_hash());
    REQUIRE(first.value().metadata_hash(generation, config)
        == second.value().metadata_hash(generation, config));

    const auto different_seed = generate_macro_geography(
        generation_configuration(generation.seed.value() + 1U), config);
    REQUIRE(different_seed);
    REQUIRE(first.value().content_hash() != different_seed.value().content_hash());
}

TEST_CASE("Macro geography produces coherent land, relief, landmass and mountain fields") {
    const auto generated = generate_macro_geography(
        generation_configuration(), macro_configuration());
    if (!generated) FAIL(generated.error().message);
    REQUIRE(generated);
    const auto& samples = generated.value().samples;
    std::uint64_t land_count{0U};
    std::uint64_t mountain_count{0U};
    std::uint32_t maximum_landmass_id{0U};
    std::uint32_t maximum_mountain_belt_id{0U};
    for (const auto& sample : samples) {
        if (sample.is_land) {
            ++land_count;
            if (sample.is_mountain) ++mountain_count;
            maximum_mountain_belt_id = std::max(maximum_mountain_belt_id, sample.mountain_belt_id);
            REQUIRE(sample.landmass_id > 0U);
            REQUIRE((sample.is_mountain ? sample.mountain_belt_id > 0U : sample.mountain_belt_id == 0U));
            REQUIRE(sample.elevation >= 0);
            REQUIRE((sample.landmass_kind == LandmassKind::major
                || sample.landmass_kind == LandmassKind::island
                || sample.landmass_kind == LandmassKind::fragment));
            maximum_landmass_id = std::max(maximum_landmass_id, sample.landmass_id);
        } else {
            REQUIRE(sample.landmass_id == 0U);
            REQUIRE_FALSE(sample.is_mountain);
            REQUIRE(sample.mountain_belt_id == 0U);
            REQUIRE(sample.elevation < 0);
        }
    }
    REQUIRE(land_count > 0U);
    REQUIRE(land_count < samples.size());
    REQUIRE(maximum_landmass_id > 1U);
    REQUIRE(mountain_count > 0U);
    REQUIRE(maximum_mountain_belt_id > 0U);
    for (std::uint32_t y = 0; y < generated.value().rows; ++y) {
        for (std::uint32_t x = 0; x < generated.value().columns; ++x) {
            const auto index = static_cast<std::size_t>(y) * generated.value().columns + x;
            const auto& sample = samples[index];
            if (!sample.is_land) continue;
            if (x + 1U < generated.value().columns) {
                const auto& east = samples[index + 1U];
                if (east.is_land) REQUIRE(east.landmass_id == sample.landmass_id);
            }
            if (y + 1U < generated.value().rows) {
                const auto& south = samples[index + generated.value().columns];
                if (south.is_land) REQUIRE(south.landmass_id == sample.landmass_id);
            }
        }
    }
}

TEST_CASE("Drainage edges remain in bounds and strictly decrease a deterministic ordering") {
    const auto generated = generate_macro_geography(
        generation_configuration(), macro_configuration());
    if (!generated) FAIL(generated.error().message);
    REQUIRE(generated);
    const auto& samples = generated.value().samples;
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const auto& sample = samples[index];
        if (!sample.is_land) {
            REQUIRE(sample.downstream_sample_index == no_downstream_sample);
            continue;
        }
        if (sample.downstream_sample_index == no_downstream_sample) {
            REQUIRE((sample.drainage_terminal == DrainageTerminal::boundary_outlet
                || sample.drainage_terminal == DrainageTerminal::closed_basin));
            REQUIRE(sample.basin_id > 0U);
            continue;
        }
        REQUIRE(sample.downstream_sample_index < samples.size());
        const auto& target = samples[static_cast<std::size_t>(sample.downstream_sample_index)];
        if (target.is_land) {
            REQUIRE((target.elevation < sample.elevation
                || (target.elevation == sample.elevation
                    && sample.downstream_sample_index < index)));
            REQUIRE(target.basin_id == sample.basin_id);
        } else {
            REQUIRE(sample.drainage_terminal == DrainageTerminal::ocean_outlet);
            REQUIRE(sample.basin_id == 0U);
        }
    }
}

TEST_CASE("Independent generation domains do not consume one another's random streams") {
    const auto generation = generation_configuration();
    GenerationContext context{generation};
    auto relief = context.create_rng("stage5.macro-relief.v1");
    auto mountains_before = context.create_rng("stage5.mountain-belts.v1");
    REQUIRE(relief);
    REQUIRE(mountains_before);
    auto relief_rng = relief.value();
    for (int i = 0; i < 1000; ++i) static_cast<void>(relief_rng.next_u32());
    auto mountains_after = context.create_rng("stage5.mountain-belts.v1");
    REQUIRE(mountains_after);
    auto before = mountains_before.value();
    auto after = mountains_after.value();
    REQUIRE(before.next_u64() == after.next_u64());
}

TEST_CASE("Seed corpus preserves land fraction, component distribution and drainage invariants") {
    const auto config = macro_configuration();
    std::ofstream report{"macro-geography-seed-corpus.txt", std::ios::out | std::ios::trunc};
    REQUIRE(report.good());
    std::uint64_t overlapping_envelope_pairs_total{0U};
    report << "seed,land_fraction_ppm,landmass_count,major_count,island_count,fragment_count,"
              "largest_component_samples,smallest_component_samples,mountain_belt_count,largest_belt_samples,smallest_belt_samples,mountain_samples,"
              "minimum_elevation,maximum_elevation,ocean_outlets,boundary_outlets,closed_basins,overlapping_continent_envelopes\n";
    for (const std::uint64_t seed : {1ULL, 2ULL, 3ULL, 17ULL, 42ULL, 99ULL, 1234567ULL}) {
        const auto generated = generate_macro_geography(generation_configuration(seed), config);
        if (!generated) FAIL(generated.error().message);
        REQUIRE(generated);
        REQUIRE(generated.value().validate());
        std::uint64_t land_count{0U};
        std::uint64_t mountain_count{0U};
        std::uint64_t ocean_outlets{0U};
        std::uint64_t boundary_outlets{0U};
        std::uint64_t closed_basins{0U};
        std::int32_t minimum_elevation = std::numeric_limits<std::int32_t>::max();
        std::int32_t maximum_elevation = std::numeric_limits<std::int32_t>::min();
        std::uint32_t maximum_landmass_id{0U};
        std::uint32_t maximum_mountain_belt_id{0U};
        for (const auto& sample : generated.value().samples) {
            if (!sample.is_land) continue;
            ++land_count;
            if (sample.is_mountain) ++mountain_count;
            maximum_mountain_belt_id = std::max(maximum_mountain_belt_id, sample.mountain_belt_id);
            minimum_elevation = std::min(minimum_elevation, sample.elevation);
            maximum_elevation = std::max(maximum_elevation, sample.elevation);
            maximum_landmass_id = std::max(maximum_landmass_id, sample.landmass_id);
            if (sample.drainage_terminal == DrainageTerminal::ocean_outlet) ++ocean_outlets;
            if (sample.drainage_terminal == DrainageTerminal::boundary_outlet) ++boundary_outlets;
            if (sample.drainage_terminal == DrainageTerminal::closed_basin) ++closed_basins;
        }
        const auto total = static_cast<std::uint64_t>(generated.value().samples.size());
        const auto observed_ppm = land_count * 1000000U / total;
        REQUIRE(observed_ppm >= 399000U);
        REQUIRE(observed_ppm <= 401000U);
        REQUIRE(maximum_landmass_id >= 2U);
        std::vector<std::uint64_t> component_areas(maximum_landmass_id + 1U, 0U);
        std::vector<LandmassKind> component_kinds(
            maximum_landmass_id + 1U, LandmassKind::fragment);
        for (const auto& sample : generated.value().samples) {
            if (!sample.is_land) continue;
            ++component_areas[sample.landmass_id];
            component_kinds[sample.landmass_id] = sample.landmass_kind;
        }
        std::uint64_t major_components{0U};
        std::uint64_t island_components{0U};
        std::uint64_t fragment_components{0U};
        for (std::uint32_t id = 1U; id <= maximum_landmass_id; ++id) {
            REQUIRE(component_areas[id] > 0U);
            if (id > 1U) REQUIRE(component_areas[id - 1U] >= component_areas[id]);
            if (component_kinds[id] == LandmassKind::major) ++major_components;
            if (component_kinds[id] == LandmassKind::island) ++island_components;
            if (component_kinds[id] == LandmassKind::fragment) ++fragment_components;
        }
        REQUIRE(major_components >= config.minimum_major_landmasses);
        REQUIRE(major_components <= config.maximum_major_landmasses);
        REQUIRE(generated.value().continents.size() == major_components);
        std::uint64_t overlapping_envelopes{0U};
        for (std::size_t continent_index = 0;
             continent_index < generated.value().continents.size(); ++continent_index) {
            const auto& continent = generated.value().continents[continent_index];
            REQUIRE(continent.id.value == continent_index + 1U);
            REQUIRE(continent.sample_count > 0U);
            REQUIRE(continent.bounds.valid());
            REQUIRE(generated.value().world_bounds.contains_bounds(continent.bounds));
            for (std::size_t other = continent_index + 1U;
                 other < generated.value().continents.size(); ++other) {
                const auto& candidate = generated.value().continents[other];
                const bool overlaps = continent.bounds.min.x < candidate.bounds.max.x
                    && candidate.bounds.min.x < continent.bounds.max.x
                    && continent.bounds.min.y < candidate.bounds.max.y
                    && candidate.bounds.min.y < continent.bounds.max.y;
                if (overlaps) ++overlapping_envelopes;
            }
        }
        overlapping_envelope_pairs_total += overlapping_envelopes;
        REQUIRE(island_components > 0U);
        REQUIRE(mountain_count > 0U);
        REQUIRE(maximum_mountain_belt_id > 0U);
        std::vector<std::uint64_t> belt_areas(maximum_mountain_belt_id + 1U, 0U);
        for (const auto& sample : generated.value().samples)
            if (sample.is_mountain) ++belt_areas[sample.mountain_belt_id];
        for (std::uint32_t id = 1U; id <= maximum_mountain_belt_id; ++id) {
            REQUIRE(belt_areas[id] > 0U);
            if (id > 1U) REQUIRE(belt_areas[id - 1U] >= belt_areas[id]);
        }
        REQUIRE(minimum_elevation >= 0);
        REQUIRE(maximum_elevation <= static_cast<std::int32_t>(
            config.elevation_amplitude + config.elevation_amplitude / 16U));
        REQUIRE(ocean_outlets + boundary_outlets + closed_basins > 0U);
        report << seed << ',' << observed_ppm << ',' << maximum_landmass_id << ','
               << major_components << ',' << island_components << ',' << fragment_components << ','
               << component_areas[1U] << ',' << component_areas[maximum_landmass_id] << ','
               << maximum_mountain_belt_id << ',' << belt_areas[1U] << ','
               << belt_areas[maximum_mountain_belt_id] << ',' << mountain_count << ','
               << minimum_elevation << ',' << maximum_elevation << ','
               << ocean_outlets << ',' << boundary_outlets << ',' << closed_basins << ','
               << overlapping_envelopes << '\n';
    }
    report.close();
    REQUIRE(report.good());
    REQUIRE(overlapping_envelope_pairs_total > 0U);
}

TEST_CASE("Flat and equal-height drainage remains acyclic with deterministic row-major tie breaks") {
    auto generation = generation_configuration(42U);
    auto config = macro_configuration();
    config.columns = 16U;
    config.rows = 8U;
    config.minimum_major_landmasses = 1U;
    config.maximum_major_landmasses = 16U;
    config.minimum_major_landmass_samples = 8U;
    config.minimum_island_samples = 4U;
    config.elevation_amplitude = 1U;
    config.mountain_threshold_ppm = 500000U;
    config.memory_budget_bytes = 1024U * 1024U;
    config.boundary_outlets_enabled = false;
    const auto generated = generate_macro_geography(generation, config);
    if (!generated) FAIL(generated.error().message);
    REQUIRE(generated);
    REQUIRE(generated.value().validate());
    std::uint64_t equal_height_edges{0U};
    for (std::size_t index = 0; index < generated.value().samples.size(); ++index) {
        const auto& sample = generated.value().samples[index];
        if (!sample.is_land || sample.downstream_sample_index == no_downstream_sample)
            continue;
        const auto& target = generated.value().samples[
            static_cast<std::size_t>(sample.downstream_sample_index)];
        if (target.is_land && target.elevation == sample.elevation) {
            ++equal_height_edges;
            REQUIRE(sample.downstream_sample_index < index);
        }
    }
    REQUIRE(equal_height_edges > 0U);
}
