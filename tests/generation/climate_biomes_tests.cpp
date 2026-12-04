#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/macro_geography.hpp"

#include <catch2/catch_test_macros.hpp>

#include <utility>

using namespace eldoria::generation;

namespace {
ClimateBiomes valid_artifact() {
    ClimateBiomes artifact{};
    artifact.world_id = {7U};
    artifact.world_bounds = {{0, 0}, {2, 1}};
    artifact.columns = 2U;
    artifact.rows = 1U;
    artifact.macro_geography_schema_version = macro_geography_schema_version;
    artifact.macro_geography_configuration_schema_version =
        macro_geography_configuration_schema_version;
    artifact.generator_version = {1U, 0U, 0U};
    artifact.seed = 42U;
    artifact.samples.resize(2U);
    artifact.samples[0].is_land = true;
    artifact.samples[0].biome = Biome::temperate_grassland_steppe;
    artifact.samples[0].seasons[0] = {12000, 25000U, 400000U};
    artifact.samples[1].is_land = false;
    artifact.samples[1].biome = Biome::none;
    return artifact;
}

GenerationConfiguration test_generation_configuration() {
    return {GenerationSeed{0x123456789ABCDEF0ULL},
        {eldoria::world::WorldId{7U}, {{-128, -64}, {128, 64}}, {16, 8}},
        current_configuration_schema_version, "eldoria.gy06.tests", {1U, 0U, 0U}};
}

MacroGeographyConfiguration test_geography_configuration() {
    MacroGeographyConfiguration configuration{};
    configuration.columns = 64U;
    configuration.rows = 32U;
    configuration.target_land_fraction_ppm = 400000U;
    configuration.minimum_major_landmasses = 2U;
    configuration.maximum_major_landmasses = 32U;
    configuration.minimum_major_landmass_samples = 32U;
    configuration.minimum_island_samples = 4U;
    configuration.elevation_amplitude = 10000U;
    configuration.mountain_threshold_ppm = 700000U;
    configuration.memory_budget_bytes = 16U * 1024U * 1024U;
    return configuration;
}
} // namespace

TEST_CASE("Climate artifact canonical bytes are stable and exclude stored hashes") {
    auto first = valid_artifact();
    auto second = valid_artifact();
    first.content_hash = 123U;
    first.metadata_hash = 456U;
    second.content_hash = 999U;
    second.metadata_hash = 888U;
    const auto first_bytes = first.canonical_bytes();
    const auto second_bytes = second.canonical_bytes();
    REQUIRE(first_bytes);
    REQUIRE(second_bytes);
    REQUIRE(first_bytes.value() == second_bytes.value());
    REQUIRE(first.calculate_content_hash());
    REQUIRE(first.calculate_content_hash().value() == second.calculate_content_hash().value());
    REQUIRE(first.calculate_content_hash().value() == 0x19BC172D33CDA3ADULL);
}

TEST_CASE("Climate artifact metadata hash tracks generation provenance") {
    auto artifact = valid_artifact();
    const auto initial = artifact.calculate_metadata_hash();
    artifact.seed = 43U;
    REQUIRE(artifact.calculate_metadata_hash() != initial);
    const auto changed_seed_hash = artifact.calculate_metadata_hash();
    artifact.climate_configuration_hash = 99U;
    REQUIRE(artifact.calculate_metadata_hash() != changed_seed_hash);
}

TEST_CASE("Climate artifact canonical serialization rejects invalid samples") {
    auto artifact = valid_artifact();
    artifact.samples[0].biome = Biome::none;
    REQUIRE_FALSE(artifact.canonical_bytes());
}

TEST_CASE("Climate generation graph assembles a deterministic versioned artifact") {
    const auto generation = test_generation_configuration();
    const auto geography_configuration = test_geography_configuration();
    auto first_geography = generate_macro_geography(generation, geography_configuration);
    REQUIRE(first_geography);
    GenerationContext first_context{generation};
    REQUIRE(first_context.put_output("macro_geography", std::move(first_geography.value())));
    const ClimateConfig climate_configuration{};
    const auto first = generate_climate_biomes(
        first_context, geography_configuration, climate_configuration);
    REQUIRE(first);

    auto second_geography = generate_macro_geography(generation, geography_configuration);
    REQUIRE(second_geography);
    GenerationContext second_context{generation};
    REQUIRE(second_context.put_output("macro_geography", std::move(second_geography.value())));
    const auto second = generate_climate_biomes(
        second_context, geography_configuration, climate_configuration);
    REQUIRE(second);
    REQUIRE(first.value().content_hash == second.value().content_hash);
    REQUIRE(first.value().content_hash == first.value().calculate_content_hash().value());
    REQUIRE(first.value().metadata_hash == second.value().metadata_hash);
    REQUIRE(first.value().metadata_hash == first.value().calculate_metadata_hash());
    REQUIRE(first.value().samples == second.value().samples);
    REQUIRE(first.value().validate());
}


TEST_CASE("Climate generation requires MacroGeography as a typed context input") {
    const auto generation = test_generation_configuration();
    GenerationContext missing_input{generation};
    const auto geography_configuration = test_geography_configuration();
    const ClimateConfig climate_configuration{};
    REQUIRE_FALSE(generate_climate_biomes(
        missing_input, geography_configuration, climate_configuration));

    GenerationContext wrong_type{generation};
    REQUIRE(wrong_type.put_output("macro_geography", std::uint32_t{7U}));
    REQUIRE_FALSE(generate_climate_biomes(
        wrong_type, geography_configuration, climate_configuration));
}
