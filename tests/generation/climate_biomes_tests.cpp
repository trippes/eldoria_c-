#include "eldoria/generation/climate_biomes.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace eldoria::generation;\n#include "eldoria/generation/macro_geography.hpp"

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
