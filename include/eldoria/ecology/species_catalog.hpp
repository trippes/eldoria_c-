#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/core/strong_id.hpp"
#include "eldoria/generation/generation_seed.hpp"
#include <cstdint>
#include <string>
#include <vector>
namespace eldoria::ecology
{
struct PlantSpeciesTag final
{
};
struct AnimalSpeciesTag final
{
};
using PlantSpeciesId = core::StrongId<PlantSpeciesTag>;
using AnimalSpeciesId = core::StrongId<AnimalSpeciesTag>;
inline constexpr std::uint32_t species_catalog_schema_version = 2U;
inline constexpr std::uint32_t species_generator_version = 2U;
inline constexpr std::uint32_t ecology_scale = 1'000'000U;
enum class PlantGrowthForm : std::uint8_t
{
    ground_cover,
    herb,
    shrub,
    tree
};
enum class TrophicRole : std::uint8_t
{
    herbivore,
    carnivore,
    omnivore
};
struct PlantSpecies final
{
    PlantSpeciesId id{};
    PlantGrowthForm growth_form{PlantGrowthForm::herb};
    std::uint32_t temperature_min_ppm{0U}, temperature_max_ppm{ecology_scale};
    std::uint32_t moisture_min_ppm{0U}, moisture_max_ppm{ecology_scale};
    std::uint32_t light_preference_ppm{500'000U}, growth_rate_ppm{0U};
    std::uint32_t biomass_capacity{0U}, spread_rate_ppm{0U}, forage_value_ppm{0U};
    std::uint32_t definition_version{1U};
    [[nodiscard]] friend bool operator==(const PlantSpecies &, const PlantSpecies &) = default;
};
struct AnimalSpecies final
{
    AnimalSpeciesId id{};
    TrophicRole trophic_role{TrophicRole::herbivore};
    std::uint32_t temperature_min_ppm{0U}, temperature_max_ppm{ecology_scale};
    std::uint32_t moisture_min_ppm{0U}, moisture_max_ppm{ecology_scale};
    std::uint32_t habitat_preference_mask{0U}, food_demand_ppm{0U};
    std::uint32_t reproduction_rate_ppm{0U}, mortality_rate_ppm{0U};
    std::uint32_t carrying_need_ppm{0U}, spread_rate_ppm{0U}, definition_version{1U};
    std::vector<PlantSpeciesId> plant_food_species;
    std::vector<AnimalSpeciesId> prey_species;
    [[nodiscard]] friend bool operator==(const AnimalSpecies &, const AnimalSpecies &) = default;
};
struct SpeciesCatalogConfiguration final
{
    std::uint32_t plant_species_count{16U}, animal_species_count{12U},
        maximum_species_per_kind{256U};
};
struct SpeciesCatalog final
{
    std::uint32_t schema_version{species_catalog_schema_version},
        generator_version{species_generator_version};
    generation::WorldSeed world_seed{0U};
    std::vector<PlantSpecies> plants;
    std::vector<AnimalSpecies> animals;
    std::uint64_t canonical_hash{0U};
    [[nodiscard]] friend bool operator==(const SpeciesCatalog &, const SpeciesCatalog &) = default;
};
[[nodiscard]] core::Result<void>
validate_species_catalog_configuration(const SpeciesCatalogConfiguration &);
[[nodiscard]] core::Result<void> validate_species_catalog(const SpeciesCatalog &);
[[nodiscard]] core::Result<SpeciesCatalog>
generate_species_catalog(generation::WorldSeed, const SpeciesCatalogConfiguration & = {});
[[nodiscard]] std::uint64_t species_catalog_hash(const SpeciesCatalog &) noexcept;
} // namespace eldoria::ecology
