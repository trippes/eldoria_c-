#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/ecology/ecology_state.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/macro_geography.hpp"
namespace eldoria::ecology
{
struct EcologyGenerationConfiguration final
{
    SpeciesCatalogConfiguration species{};
    std::uint32_t minimum_initial_suitability_ppm{350'000U};
    std::uint32_t animal_establishment_threshold_ppm{500'000U};
    std::uint32_t maximum_initial_animals_per_population{250U};
    std::uint8_t initial_season_index{0U};
};
struct EcologyGenerationArtifact final
{
    std::uint32_t artifact_schema_version{2U};
    SpeciesCatalog species_catalog{};
    EcologyState state{};
    std::uint64_t canonical_hash{0U};
};
[[nodiscard]] core::Result<EcologyGenerationArtifact>
generate_initial_ecology(const generation::MacroGeography &, const generation::ClimateBiomes &,
                         const EcologyGenerationConfiguration & = {});
} // namespace eldoria::ecology
