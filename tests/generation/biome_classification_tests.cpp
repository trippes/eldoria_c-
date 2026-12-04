#include "eldoria/generation/biome_classification.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

using namespace eldoria::generation;

namespace {
AnnualClimateIndices climate(std::int32_t temperature, std::uint32_t precipitation,
    std::uint32_t aridity) {
    return {temperature, precipitation, aridity, maximum_aridity_ppm - aridity};
}
MacroGeographySample land_sample(bool mountain = false, std::int32_t elevation = 0) {
    MacroGeographySample sample{};
    sample.is_land = true;
    sample.is_mountain = mountain;
    sample.elevation = elevation;
    return sample;
}
}

TEST_CASE("Annual climate indices use deterministic fixed-point arithmetic") {
    const SeasonalTemperatureValues temperatures{30000, 10000, -10000, -10000};
    const SeasonalPrecipitationValues precipitation{25000U, 25000U, 25000U, 25000U};
    const auto result = derive_annual_climate_indices(temperatures, precipitation);
    REQUIRE(result);
    REQUIRE(result.value().mean_temperature_milli == 5000);
    REQUIRE(result.value().annual_precipitation_milli == 100000U);
    REQUIRE(result.value().aridity_ppm == 611650U);
    REQUIRE(result.value().humidity_ppm == 388350U);
}

TEST_CASE("Annual mean temperature rounds exact halves away from zero") {
    const SeasonalPrecipitationValues precipitation{0U, 0U, 0U, 0U};
    const auto positive = derive_annual_climate_indices({1, 1, 0, 0}, precipitation);
    const auto negative = derive_annual_climate_indices({-1, -1, 0, 0}, precipitation);
    REQUIRE(positive);
    REQUIRE(negative);
    REQUIRE(positive.value().mean_temperature_milli == 1);
    REQUIRE(negative.value().mean_temperature_milli == -1);
}

TEST_CASE("Annual climate derivation rejects out-of-range seasonal input") {
    REQUIRE_FALSE(derive_annual_climate_indices(
        {0, 0, maximum_temperature_milli + 1, 0}, {0U, 0U, 0U, 0U}));
    REQUIRE_FALSE(derive_annual_climate_indices(
        {0, 0, 0, 0}, {0U, 0U, maximum_precipitation_milli + 1U, 0U}));
}

TEST_CASE("Every catalogue biome has a deterministic positive fixture") {
    const ClimateConfig configuration{};
    const std::array<std::pair<AnnualClimateIndices, Biome>, 12U> fixtures{{
        {climate(30000, 350000U, 100000U), Biome::tropical_rainforest},
        {climate(30000, 200000U, 400000U), Biome::tropical_seasonal_forest},
        {climate(30000, 100000U, 600000U), Biome::savanna},
        {climate(30000, 20000U, 950000U), Biome::hot_desert},
        {climate(0, 30000U, 950000U), Biome::cold_desert},
        {climate(10000, 90000U, 300000U), Biome::temperate_grassland_steppe},
        {climate(12000, 250000U, 200000U), Biome::temperate_deciduous_forest},
        {climate(0, 200000U, 300000U), Biome::temperate_coniferous_forest},
        {climate(10000, 150000U, 700000U), Biome::mediterranean_woodland_shrubland},
        {climate(-15000, 200000U, 400000U), Biome::boreal_forest_taiga},
        {climate(-40000, 80000U, 800000U), Biome::tundra},
        {climate(10000, 100000U, 500000U), Biome::alpine}
    }};
    for (std::size_t index = 0U; index < fixtures.size(); ++index) {
        const bool mountain = fixtures[index].second == Biome::alpine;
        const auto result = classify_biome(land_sample(mountain), fixtures[index].first, configuration);
        REQUIRE(result);
        REQUIRE(result.value() == fixtures[index].second);
    }
}

TEST_CASE("Biome thresholds include their lower, exact, and upper boundaries") {
    const ClimateConfig configuration{};
    const auto& rainforest = configuration.biome_thresholds[0U];
    for (const auto temperature : {rainforest.minimum_mean_temperature_milli,
             rainforest.maximum_mean_temperature_milli}) {
        const auto result = classify_biome(land_sample(),
            climate(temperature, rainforest.minimum_annual_precipitation_milli,
                rainforest.minimum_aridity_ppm), configuration);
        REQUIRE(result);
        REQUIRE(result.value() == Biome::tropical_rainforest);
    }
    const auto below = classify_biome(land_sample(),
        climate(rainforest.minimum_mean_temperature_milli - 1,
            rainforest.minimum_annual_precipitation_milli, rainforest.minimum_aridity_ppm),
        configuration);
    const auto above = classify_biome(land_sample(),
        climate(rainforest.minimum_mean_temperature_milli,
            rainforest.minimum_annual_precipitation_milli - 1U, rainforest.minimum_aridity_ppm),
        configuration);
    REQUIRE(below);
    REQUIRE(above);
    REQUIRE(below.value() != Biome::tropical_rainforest);
    REQUIRE(above.value() != Biome::tropical_rainforest);
}

TEST_CASE("Mediterranean aridity threshold boundaries are inclusive and deterministic") {
    const ClimateConfig configuration{};
    const auto at_minimum = classify_biome(land_sample(),
        climate(10000, 150000U, 451000U), configuration);
    const auto at_maximum = classify_biome(land_sample(),
        climate(10000, 150000U, 850000U), configuration);
    const auto below_minimum = classify_biome(land_sample(),
        climate(10000, 150000U, 450999U), configuration);
    const auto above_maximum = classify_biome(land_sample(),
        climate(10000, 150000U, 850001U), configuration);
    REQUIRE(at_minimum);
    REQUIRE(at_maximum);
    REQUIRE(below_minimum);
    REQUIRE(above_maximum);
    REQUIRE(at_minimum.value() == Biome::mediterranean_woodland_shrubland);
    REQUIRE(at_maximum.value() == Biome::mediterranean_woodland_shrubland);
    REQUIRE(below_minimum.value() != Biome::mediterranean_woodland_shrubland);
    REQUIRE(above_maximum.value() != Biome::mediterranean_woodland_shrubland);
}

TEST_CASE("Alpine override and catalogue precedence are stable") {
    const ClimateConfig configuration{};
    const auto mountain = classify_biome(land_sample(true),
        climate(30000, 350000U, 100000U), configuration);
    REQUIRE(mountain);
    REQUIRE(mountain.value() == Biome::alpine);

    auto overlapping = configuration;
    overlapping.biome_thresholds[1U] = overlapping.biome_thresholds[0U];
    const auto overlap = classify_biome(land_sample(),
        climate(30000, 350000U, 100000U), overlapping);
    REQUIRE(overlap);
    REQUIRE(overlap.value() == Biome::tropical_rainforest);
}

TEST_CASE("Sea samples remain unclassified and every land sample gets one biome") {
    MacroGeography geography{};
    geography.world_id = eldoria::world::WorldId{1U};
    geography.world_bounds = {{0, 0}, {2, 1}};
    geography.columns = 2U;
    geography.rows = 1U;
    geography.continents = {
        {eldoria::world::ContinentId{1U}, 1U, {{0, 0}, {1, 1}}}
    };
    geography.samples.resize(2U);
    geography.samples[0].landmass_id = 1U;
    geography.samples[0].continent_id = eldoria::world::ContinentId{1U};
    geography.samples[0].elevation = 1;
    geography.samples[0].landmass_kind = LandmassKind::major;
    geography.samples[0].drainage_terminal = DrainageTerminal::boundary_outlet;
    geography.samples[0].basin_id = 1U;
    geography.samples[0].is_land = true;
    geography.samples[1].elevation = -1;

    const std::vector<SeasonalTemperatureValues> temperatures{
        {30000, 30000, 30000, 30000}, {0, 0, 0, 0}};
    const std::vector<SeasonalPrecipitationValues> precipitation{
        {25000U, 25000U, 25000U, 25000U}, {0U, 0U, 0U, 0U}};
    const auto result = classify_biomes(geography, temperatures, precipitation, ClimateConfig{});
    REQUIRE(result);
    REQUIRE(result.value().size() == 2U);
    REQUIRE(is_land_biome(result.value()[0U].biome));
    REQUIRE(result.value()[1U].biome == Biome::none);
}

TEST_CASE("Biome classifier rejects mismatched climate fields and invalid indices") {
    MacroGeography geography{};
    geography.world_id = eldoria::world::WorldId{1U};
    geography.world_bounds = {{0, 0}, {1, 1}};
    geography.columns = 1U;
    geography.rows = 1U;
    geography.samples.push_back(land_sample());
    REQUIRE_FALSE(classify_biomes(geography, {}, {}, ClimateConfig{}));

    const auto invalid = classify_biome(land_sample(),
        climate(0, 0U, maximum_aridity_ppm + 1U), ClimateConfig{});
    REQUIRE_FALSE(invalid);
}
