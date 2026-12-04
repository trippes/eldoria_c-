#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/climate_config.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
using namespace eldoria::generation;
TEST_CASE("Climate fixed-point units and enum codes are stable") {
    REQUIRE(climate_fixed_scale == 1000);
    REQUIRE(climate_season_count == 4U);
    REQUIRE(static_cast<std::uint8_t>(climate_rounding) == 0U);
    REQUIRE(static_cast<std::uint8_t>(climate_overflow) == 0U);
    REQUIRE(static_cast<std::uint8_t>(ClimateSeason::spring) == 0U);
    REQUIRE(static_cast<std::uint8_t>(ClimateSeason::summer) == 1U);
    REQUIRE(static_cast<std::uint8_t>(ClimateSeason::autumn) == 2U);
    REQUIRE(static_cast<std::uint8_t>(ClimateSeason::winter) == 3U);
    REQUIRE(static_cast<std::uint8_t>(Biome::tropical_rainforest) == 1U);
    REQUIRE(static_cast<std::uint8_t>(Biome::alpine) == biome_catalog_size);
    REQUIRE_FALSE(is_land_biome(Biome::none));
    REQUIRE(is_land_biome(Biome::alpine));
    REQUIRE_FALSE(is_valid_climate_season(static_cast<ClimateSeason>(255U)));
    REQUIRE_FALSE(is_valid_wind_direction(static_cast<WindDirection>(255U)));
    REQUIRE_FALSE(is_valid_biome(static_cast<Biome>(255U)));
}
TEST_CASE("Default climate configuration validates") {
    const ClimateConfig configuration{};
    REQUIRE(configuration.validate());
    REQUIRE(configuration.schema_version == climate_configuration_schema_version);
    REQUIRE(configuration.algorithm_version == climate_generator_algorithm_version);
    REQUIRE(configuration.seasons[0].prevailing_wind == WindDirection::west);
    REQUIRE(configuration.seasons[1].northern_temperature_offset_milli == 10000);
    REQUIRE(configuration.seasons[1].southern_temperature_offset_milli == -10000);
    REQUIRE(configuration.seasons[3].northern_temperature_offset_milli == -10000);
    REQUIRE(configuration.seasons[3].southern_temperature_offset_milli == 10000);
}
TEST_CASE("Climate configuration rejects unsupported versions and invalid coefficients") {
    auto configuration = ClimateConfig{};
    configuration.schema_version += 1U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.elevation_lapse_denominator = 0U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.orographic_lift_denominator = 0U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.wind_moisture_transport_ppm = maximum_aridity_ppm + 1U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.elevation_lapse_numerator = maximum_climate_coefficient + 1U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.maximum_precipitation_milli = 100U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.ocean_moisture_milli = configuration.maximum_precipitation_milli + 1U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.distance_moisture_loss_milli = configuration.maximum_precipitation_milli + 1U;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.seasons[1].prevailing_wind = static_cast<WindDirection>(255U);
    REQUIRE_FALSE(configuration.validate());
}
TEST_CASE("Climate configuration rejects inverted biome threshold ranges") {
    auto configuration = ClimateConfig{};
    configuration.biome_thresholds[0].minimum_mean_temperature_milli = 1000;
    configuration.biome_thresholds[0].maximum_mean_temperature_milli = -1000;
    REQUIRE_FALSE(configuration.validate());
    configuration = ClimateConfig{};
    configuration.biome_thresholds[4].minimum_elevation = 10;
    configuration.biome_thresholds[4].maximum_elevation = -10;
    REQUIRE_FALSE(configuration.validate());
}
TEST_CASE("Climate configuration rejects inverted aridity threshold ranges") {
    auto configuration = ClimateConfig{};
    configuration.biome_thresholds[8U].minimum_aridity_ppm = 850001U;
    configuration.biome_thresholds[8U].maximum_aridity_ppm = 850000U;
    REQUIRE_FALSE(configuration.validate());
}
TEST_CASE("Climate artifact validates grid, fixed-point ranges, and land sea separation") {
    ClimateBiomes artifact{};
    artifact.world_id = eldoria::world::WorldId{1U};
    artifact.world_bounds = {{0, 0}, {2, 2}};
    artifact.columns = 2U;
    artifact.rows = 2U;
    artifact.macro_geography_schema_version = 1U;
    artifact.macro_geography_configuration_schema_version = 1U;
    artifact.samples.resize(4U);
    artifact.samples[0].is_land = true;
    artifact.samples[0].biome = Biome::tropical_rainforest;
    artifact.samples[1].is_land = true;
    artifact.samples[1].biome = Biome::alpine;
    REQUIRE(artifact.validate());
    REQUIRE(artifact.format_version == climate_biomes_format_version);
    REQUIRE(artifact.content_hash == 0U);
    REQUIRE(artifact.metadata_hash == 0U);
    auto invalid_format = artifact;
    invalid_format.format_version += 1U;
    REQUIRE_FALSE(invalid_format.validate());
    auto invalid_sea = artifact;
    invalid_sea.samples[2].biome = Biome::tundra;
    REQUIRE_FALSE(invalid_sea.validate());
    auto invalid_count = artifact;
    invalid_count.samples.pop_back();
    REQUIRE_FALSE(invalid_count.validate());
    auto invalid_temperature = artifact;
    invalid_temperature.samples[0].seasons[0].temperature_milli = maximum_temperature_milli + 1;
    REQUIRE_FALSE(invalid_temperature.validate());
    auto invalid_generator = artifact;
    invalid_generator.generator_id.clear();
    REQUIRE_FALSE(invalid_generator.validate());
    auto invalid_seed_version = artifact;
    invalid_seed_version.seed_derivation_version = "unknown";
    REQUIRE_FALSE(invalid_seed_version.validate());
    auto invalid_macro_schema = artifact;
    invalid_macro_schema.macro_geography_schema_version += 1U;
    REQUIRE_FALSE(invalid_macro_schema.validate());
    auto invalid_macro_config_schema = artifact;
    invalid_macro_config_schema.macro_geography_configuration_schema_version += 1U;
    REQUIRE_FALSE(invalid_macro_config_schema.validate());
    auto invalid_generator_version = artifact;
    invalid_generator_version.generator_version.major = 0U;
    REQUIRE_FALSE(invalid_generator_version.validate());
}
