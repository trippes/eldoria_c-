#include "eldoria/generation/climate_fields.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>

using namespace eldoria::generation;

namespace {

[[nodiscard]] MacroGeography make_geography(bool include_sea = true) {
    MacroGeography geography{};
    geography.world_id = eldoria::world::WorldId{1U};
    geography.world_bounds = {{0, 0}, {8, 4}};
    geography.columns = 8U;
    geography.rows = 4U;
    geography.seed = 42U;
    geography.continents = {{
        eldoria::world::ContinentId{1U},
        include_sea ? 31U : 32U,
        geography.world_bounds
    }};
    geography.samples.resize(32U);
    for (std::size_t index = 0U; index < geography.samples.size(); ++index) {
        auto& sample = geography.samples[index];
        sample.landmass_id = 1U;
        sample.continent_id = eldoria::world::ContinentId{1U};
        sample.elevation = 0;
        sample.landmass_kind = LandmassKind::major;
        sample.drainage_terminal = DrainageTerminal::boundary_outlet;
        sample.basin_id = 1U;
        sample.is_land = true;
    }
    if (include_sea) {
        auto& sea = geography.samples[0U];
        sea = MacroGeographySample{};
        sea.elevation = -1;
    }
    return geography;
}

[[nodiscard]] GenerationContext make_context(const MacroGeography& geography) {
    GenerationConfiguration generation{
        GenerationSeed{geography.seed},
        {geography.world_id, geography.world_bounds, {1, 1}},
        current_configuration_schema_version,
        "eldoria.test.climate",
        {1, 0, 0}
    };
    return GenerationContext{generation};
}

} // namespace

TEST_CASE("Climate geographic fields normalize latitude and respect row orientation") {
    const auto geography = make_geography();
    ClimateConfig configuration{};
    configuration.temperature_variation_amplitude_milli = 0U;

    const auto north_first = generate_climate_geographic_fields(geography, configuration);
    REQUIRE(north_first);
    REQUIRE(north_first.value().latitude_ppm[0U] == 750000);
    REQUIRE(north_first.value().latitude_ppm[8U] == 250000);
    REQUIRE(north_first.value().latitude_ppm[16U] == -250000);
    REQUIRE(north_first.value().latitude_ppm[24U] == -750000);

    configuration.row_zero_orientation =
        LatitudeRowOrientation::row_zero_is_southern_hemisphere;
    const auto south_first = generate_climate_geographic_fields(geography, configuration);
    REQUIRE(south_first);
    REQUIRE(south_first.value().latitude_ppm[0U] == -750000);
    REQUIRE(south_first.value().latitude_ppm[24U] == 750000);
}

TEST_CASE("Ocean distance uses deterministic four-neighbour steps without world wraparound") {
    const auto geography = make_geography();
    const auto fields = generate_climate_geographic_fields(geography, ClimateConfig{});
    REQUIRE(fields);
    REQUIRE(fields.value().ocean_distance_steps[0U] == 0U);
    REQUIRE(fields.value().ocean_distance_steps[1U] == 1U);
    REQUIRE(fields.value().ocean_distance_steps[7U] == 7U);
    REQUIRE(fields.value().ocean_distance_steps[8U] == 1U);
    REQUIRE(fields.value().ocean_distance_steps[31U] == 10U);
}

TEST_CASE("A macro world without sea sources marks every ocean distance unreachable") {
    const auto geography = make_geography(false);
    REQUIRE(geography.validate());
    const auto fields = generate_climate_geographic_fields(geography, ClimateConfig{});
    REQUIRE(fields);
    for (const auto distance : fields.value().ocean_distance_steps)
        REQUIRE(distance == no_ocean_distance);
}

TEST_CASE("Seasonal temperature fields apply latitude, hemisphere season and elevation effects") {
    auto geography = make_geography();
    geography.samples[2U].elevation = 100;
    REQUIRE(geography.validate());

    ClimateConfig configuration{};
    configuration.temperature_variation_amplitude_milli = 0U;
    configuration.elevation_lapse_numerator = 1U;
    configuration.elevation_lapse_denominator = 1U;
    const auto geographic_fields =
        generate_climate_geographic_fields(geography, configuration);
    REQUIRE(geographic_fields);

    auto context = make_context(geography);
    const auto temperatures = generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), context);
    REQUIRE(temperatures);

    // Fixed-point golden values lock the v1 latitude and seasonal formula.
    REQUIRE(temperatures.value()[1U][0U] == -3750);
    REQUIRE(temperatures.value()[1U][1U] == 6250);
    REQUIRE(temperatures.value()[9U][0U] == 18750);
    REQUIRE(temperatures.value()[2U][0U] == -3850);
    // The lower-latitude northern row is warmer than the higher-latitude row.
    REQUIRE(temperatures.value()[9U][0U] > temperatures.value()[1U][0U]);
    // Same northern latitude: summer is warmer than spring by the configured offset.
    REQUIRE(temperatures.value()[1U][1U] - temperatures.value()[1U][0U] == 10000);
    // Equal absolute latitude in opposite hemispheres has equal spring temperature.
    REQUIRE(temperatures.value()[1U][0U] == temperatures.value()[25U][0U]);
    // The elevated sample is exactly 100 fixed-point units colder at lapse 1/1.
    REQUIRE(temperatures.value()[2U][0U] == temperatures.value()[1U][0U] - 100);
}

TEST_CASE("Seasonal temperature generation is deterministic and validates its context") {
    const auto geography = make_geography();
    ClimateConfig configuration{};
    const auto geographic_fields =
        generate_climate_geographic_fields(geography, configuration);
    REQUIRE(geographic_fields);

    auto first_context = make_context(geography);
    auto second_context = make_context(geography);
    const auto first = generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), first_context);
    const auto second = generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), second_context);
    REQUIRE(first);
    REQUIRE(second);
    REQUIRE(first.value() == second.value());

    auto wrong_generation = GenerationConfiguration{
        GenerationSeed{geography.seed + 1U},
        {geography.world_id, geography.world_bounds, {1, 1}},
        current_configuration_schema_version,
        "eldoria.test.climate",
        {1, 0, 0}
    };
    GenerationContext wrong_context{wrong_generation};
    REQUIRE_FALSE(generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), wrong_context));

    auto malformed_fields = geographic_fields.value();
    malformed_fields.latitude_ppm.pop_back();
    REQUIRE_FALSE(generate_seasonal_temperature_fields(
        geography, configuration, malformed_fields, first_context));
}

TEST_CASE("Temperature generation fails rather than overflowing its fixed-point range") {
    auto geography = make_geography();
    geography.samples[1U].elevation = 1000000000;
    REQUIRE(geography.validate());

    ClimateConfig configuration{};
    configuration.temperature_variation_amplitude_milli = 0U;
    configuration.elevation_lapse_numerator = maximum_climate_coefficient;
    configuration.elevation_lapse_denominator = 1U;
    const auto geographic_fields =
        generate_climate_geographic_fields(geography, configuration);
    REQUIRE(geographic_fields);
    auto context = make_context(geography);
    const auto temperatures = generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), context);
    REQUIRE_FALSE(temperatures);
    REQUIRE(temperatures.error().code == eldoria::core::ErrorCode::out_of_range);
}

TEST_CASE("Equatorial seasonal temperature uses the arithmetic mean of hemisphere offsets") {
    const auto geography = make_geography();
    ClimateConfig configuration{};
    configuration.equator_row_ppm = 375000U;
    configuration.pole_temperature_drop_milli = 0U;
    configuration.elevation_lapse_numerator = 0U;
    configuration.elevation_lapse_denominator = 1U;
    configuration.temperature_variation_amplitude_milli = 0U;
    configuration.seasons[0U].northern_temperature_offset_milli = 1200;
    configuration.seasons[0U].southern_temperature_offset_milli = -300;
    REQUIRE(configuration.validate());

    const auto geographic_fields =
        generate_climate_geographic_fields(geography, configuration);
    REQUIRE(geographic_fields);
    REQUIRE(geographic_fields.value().latitude_ppm[8U] == 0);

    auto context = make_context(geography);
    const auto temperatures = generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), context);
    REQUIRE(temperatures);
    // 30000 base + (1200 + -300) / 2 = 30450.
    REQUIRE(temperatures.value()[9U][0U] == 30450);
}
