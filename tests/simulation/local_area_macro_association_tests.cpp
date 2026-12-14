#include "eldoria/simulation/local_area_macro_association.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <vector>

using namespace eldoria;

namespace
{

static generation::MacroGeography valid_geo()
{
    generation::MacroGeography geography;
    geography.world_id = {1};
    geography.world_bounds = {{0, 0}, {8, 4}};
    geography.columns = 2;
    geography.rows = 1;
    geography.seed = 77;
    geography.samples.resize(2);

    geography.samples[0].is_land = true;
    geography.samples[0].landmass_id = 1;
    geography.samples[0].landmass_kind = generation::LandmassKind::major;
    geography.samples[0].continent_id = {1};
    geography.samples[0].elevation = 2;
    geography.samples[0].downstream_sample_index = 1;
    geography.samples[0].drainage_terminal =
        generation::DrainageTerminal::ocean_outlet;
    geography.samples[1].elevation = -1;
    geography.continents.push_back({{1}, 1, {{0, 0}, {4, 4}}});
    return geography;
}

static world::WorldDefinition geo_world()
{
    return {{1}, {{0, 0}, {8, 4}}, {1, 1}};
}

static std::vector<simulation::LocalAreaWorldLink> areas()
{
    const world::ContinentRecord continent{
        {1}, {1}, {{0, 0}, {8, 4}}};
    const world::GeographicRegionRecord region{
        {1}, {1}, {{0, 0}, {8, 4}}};

    return {
        {{1}, continent, region, {{1}, {1}, {{0, 0}, {4, 4}}}},
        {{1}, continent, region, {{2}, {1}, {{4, 0}, {8, 4}}}}};
}

} // namespace

TEST_CASE("GY09 association canonicalizes row-major ownership")
{
    auto geography = valid_geo();
    auto local_areas = areas();

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE(result);
    REQUIRE(result.value().entries.size() == 2);
    CHECK(result.value().entries[0].key.sample_index == 0);
    CHECK(result.value().entries[0].owner.value == 1);
    CHECK(result.value().entries[1].key.sample_index == 1);
    CHECK(result.value().entries[1].owner.value == 2);

    std::reverse(local_areas.begin(), local_areas.end());
    const auto shuffled = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE(shuffled);
    CHECK(shuffled.value().canonical_hash == result.value().canonical_hash);
}

TEST_CASE("GY09 association rejects unmapped samples and accepts explicit exclusion")
{
    const auto geography = valid_geo();
    auto local_areas = areas();
    local_areas.pop_back();

    const auto unmapped = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);
    REQUIRE_FALSE(unmapped);

    const auto excluded = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas,
        {{1, "outside-simulation-scope"}});

    REQUIRE(excluded);
    CHECK(excluded.value().entries[1].disposition
          == simulation::MacroSampleDisposition::excluded);
    CHECK(excluded.value().entries[1].exclusion_reason
          == "outside-simulation-scope");
}

TEST_CASE("GY09 association rejects invalid geographic ancestry")
{
    const auto geography = valid_geo();
    auto local_areas = areas();
    local_areas[0].local_area.parent_id = {99};

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE_FALSE(result);
}

TEST_CASE("GY09 association rejects a foreign world")
{
    const auto geography = valid_geo();
    auto local_areas = areas();
    local_areas[0].world = {2};

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE_FALSE(result);
}

TEST_CASE("GY09 association rejects duplicate LocalArea identity")
{
    const auto geography = valid_geo();
    auto local_areas = areas();
    local_areas[1].local_area.id = {1};

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE_FALSE(result);
}

TEST_CASE("GY09 association rejects overlapping ownership bounds")
{
    const auto geography = valid_geo();
    auto local_areas = areas();
    local_areas[1].local_area.bounds = {{3, 0}, {8, 4}};

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE_FALSE(result);
}

TEST_CASE("GY09 association rejects straddling macro samples")
{
    const auto geography = valid_geo();
    auto local_areas = areas();
    local_areas[0].local_area.bounds = {{0, 0}, {3, 4}};

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas);

    REQUIRE_FALSE(result);
}

TEST_CASE("GY09 association rejects exclusion conflicting with ownership")
{
    const auto geography = valid_geo();
    const auto local_areas = areas();

    const auto result = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas, {{0, "not-owned"}});

    REQUIRE_FALSE(result);
}

TEST_CASE("GY09 association rejects invalid exclusion records")
{
    const auto geography = valid_geo();
    auto local_areas = areas();

    const auto duplicate = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas,
        {{1, "first"}, {1, "second"}});
    REQUIRE_FALSE(duplicate);

    const auto missing_reason = simulation::build_local_area_macro_association(
        geo_world(), geography, local_areas, {{1, ""}});
    REQUIRE_FALSE(missing_reason);
}
