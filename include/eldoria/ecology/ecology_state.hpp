#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/core/strong_id.hpp"
#include "eldoria/ecology/species_catalog.hpp"
#include <cstdint>
#include <vector>
namespace eldoria::ecology
{
struct PopulationTag final
{
};
using PopulationId = core::StrongId<PopulationTag>;
using MacroSampleIndex = std::uint64_t;
inline constexpr std::uint32_t ecology_state_schema_version = 1U;
enum class SuitabilityKind : std::uint8_t
{
    plant,
    animal
};
enum class SuitabilityClass : std::uint8_t
{
    unsuitable,
    marginal,
    suitable,
    optimal
};
struct HabitatSuitability final
{
    MacroSampleIndex sample_index{0U};
    SuitabilityKind kind{SuitabilityKind::plant};
    std::uint64_t species_id{0U};
    SuitabilityClass classification{SuitabilityClass::unsuitable};
    std::uint32_t score_ppm{0U};
    [[nodiscard]] friend bool operator==(const HabitatSuitability &,
                                         const HabitatSuitability &) = default;
};
struct PlantCommunity final
{
    MacroSampleIndex sample_index{0U};
    PlantSpeciesId species_id{};
    std::uint32_t density_ppm{0U}, cover_ppm{0U}, biomass{0U};
    std::uint32_t growth_remainder{0U}, spread_remainder{0U}, stress_ppm{0U};
    [[nodiscard]] friend bool operator==(const PlantCommunity &, const PlantCommunity &) = default;
};
struct AnimalPopulation final
{
    PopulationId id{};
    MacroSampleIndex sample_index{0U};
    AnimalSpeciesId species_id{};
    std::uint64_t count{0U}, carrying_capacity{0U}, food_demand_remainder{0U};
    std::uint32_t reproduction_remainder{0U}, mortality_remainder{0U}, spread_remainder{0U};
    [[nodiscard]] friend bool operator==(const AnimalPopulation &,
                                         const AnimalPopulation &) = default;
};
struct EcologyState final
{
    std::uint32_t schema_version{ecology_state_schema_version};
    std::uint32_t macro_columns{0U}, macro_rows{0U};
    std::uint64_t last_processed_day{0U};
    std::uint64_t last_season_transition_day{0U};
    std::uint8_t season_index{0U};
    std::uint64_t daily_accumulator_ticks{0U};
    std::uint64_t seasonal_accumulator_ticks{0U};
    std::vector<HabitatSuitability> suitability;
    std::vector<PlantCommunity> plants;
    std::vector<AnimalPopulation> populations;
    [[nodiscard]] friend bool operator==(const EcologyState &, const EcologyState &) = default;
};
[[nodiscard]] core::Result<void> validate_ecology_state(const EcologyState &);
[[nodiscard]] std::uint64_t ecology_state_hash(const EcologyState &) noexcept;
} // namespace eldoria::ecology
