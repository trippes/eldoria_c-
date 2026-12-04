#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/ecology/ecology_state.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/macro_geography.hpp"
namespace eldoria::ecology
{
inline constexpr std::uint32_t ecology_generation_configuration_schema_version = 1U;
struct EcologyGenerationConfiguration final
{
    std::uint32_t schema_version{ecology_generation_configuration_schema_version};
    SpeciesCatalogConfiguration species{};
    std::uint32_t minimum_initial_suitability_ppm{350'000U};
    std::uint32_t animal_establishment_threshold_ppm{500'000U};
    std::uint32_t maximum_initial_animals_per_population{250U};
    std::uint8_t initial_season_index{0U};
};
struct EcologyGenerationArtifact final
{
    std::uint32_t artifact_schema_version{2U};
    world::WorldId world_id{};
    world::WorldBounds world_bounds{};
    std::uint32_t macro_columns{0U}, macro_rows{0U};
    std::uint32_t macro_geography_schema_version{0U};
    std::uint32_t macro_configuration_schema_version{0U};
    std::uint32_t generation_configuration_schema_version{0U};
    std::uint64_t macro_geography_content_hash{0U}, macro_geography_metadata_hash{0U};
    std::uint32_t climate_schema_version{0U};
    std::uint32_t climate_configuration_schema_version{0U};
    std::uint32_t climate_algorithm_version{0U};
    std::uint64_t climate_content_hash{0U}, climate_metadata_hash{0U};
    std::uint32_t ecology_configuration_schema_version{0U};
    std::uint32_t species_catalog_schema_version{0U}, species_generator_version{0U};
    std::uint64_t world_seed{0U};
    SpeciesCatalog species_catalog{};
    EcologyState state{};
    std::uint64_t canonical_hash{0U}, metadata_hash{0U};
};
[[nodiscard]] core::Result<EcologyGenerationArtifact>
generate_initial_ecology(const generation::MacroGeography &, const generation::ClimateBiomes &,
                         const EcologyGenerationConfiguration & = {});
} // namespace eldoria::ecology
