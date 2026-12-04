#include "eldoria/simulation/ecology_simulation.hpp"
#include <catch2/catch_test_macros.hpp>
#include <numeric>
using namespace eldoria::ecology;
using namespace eldoria::simulation;
namespace
{
struct Fixture
{
    EcologyState state{};
    SpeciesCatalog catalog{};
    generation::MacroGeography geography{};
    generation::ClimateBiomes climate{};
    Fixture()
    {
        geography.world_id = {7U};
        geography.columns = 2U;
        geography.rows = 1U;
        geography.seed = 42U;
        geography.samples.resize(2U);
        for (auto &s : geography.samples)
            s.is_land = true;
        climate.world_id = {7U};
        climate.world_bounds = {{0, 0}, {2, 1}};
        climate.columns = 2U;
        climate.rows = 1U;
        climate.seed = 42U;
        climate.macro_geography_schema_version = generation::macro_geography_schema_version;
        climate.macro_geography_configuration_schema_version =
            generation::macro_geography_configuration_schema_version;
        climate.generator_version = {1U, 0U, 0U};
        climate.samples.resize(2U);
        for (auto &s : climate.samples)
        {
            s.is_land = true;
            s.biome = generation::Biome::temperate_deciduous_forest;
        }
        catalog.world_seed = 42U;
        PlantSpecies plant{};
        plant.id = {11U};
        plant.temperature_min_ppm = 0U;
        plant.temperature_max_ppm = ecology_scale;
        plant.moisture_min_ppm = 0U;
        plant.moisture_max_ppm = ecology_scale;
        plant.growth_rate_ppm = 100000U;
        plant.biomass_capacity = 1000U;
        plant.spread_rate_ppm = 0U;
        catalog.plants.push_back(plant);
        AnimalSpecies animal{};
        animal.id = {22U};
        animal.trophic_role = TrophicRole::herbivore;
        animal.temperature_min_ppm = 0U;
        animal.temperature_max_ppm = ecology_scale;
        animal.moisture_min_ppm = 0U;
        animal.moisture_max_ppm = ecology_scale;
        animal.habitat_preference_mask =
            1U << static_cast<std::uint8_t>(generation::Biome::temperate_deciduous_forest);
        animal.food_demand_ppm = 100000U;
        animal.reproduction_rate_ppm = 100000U;
        animal.mortality_rate_ppm = 0U;
        animal.carrying_need_ppm = 100000U;
        animal.spread_rate_ppm = 500000U;
        animal.plant_food_species.push_back(PlantSpeciesId{11U});
        catalog.animals.push_back(animal);
        catalog.canonical_hash = species_catalog_hash(catalog);
        state.macro_columns = 2U;
        state.macro_rows = 1U;
        state.suitability = {
            {0U, SuitabilityKind::plant, 11U, SuitabilityClass::optimal, ecology_scale},
            {0U, SuitabilityKind::animal, 22U, SuitabilityClass::optimal, ecology_scale},
            {1U, SuitabilityKind::animal, 22U, SuitabilityClass::optimal, ecology_scale}};
        state.plants.push_back({0U, PlantSpeciesId{11U}, 100000U, 75000U, 100U, 0U, 0U, 0U});
        state.populations.push_back(
            {PopulationId{101U}, 0U, AnimalSpeciesId{22U}, 10U, 100U, 0U, 0U, 0U, 0U});
    }
};
} // namespace
TEST_CASE("Daily ecology growth, feeding, reproduction and adjacent movement are deterministic")
{
    Fixture a;
    Fixture b;
    REQUIRE(
        advance_ecology_day(a.state, a.catalog, a.geography, a.climate, 1U, WorldSeason::spring));
    REQUIRE(
        advance_ecology_day(b.state, b.catalog, b.geography, b.climate, 1U, WorldSeason::spring));
    CHECK(a.state == b.state);
    CHECK(a.state.last_processed_day == 1U);
    REQUIRE(a.state.populations.size() == 2U);
    const auto total =
        std::accumulate(a.state.populations.begin(), a.state.populations.end(), std::uint64_t{0},
                        [](auto sum, const auto &p) { return sum + p.count; });
    CHECK(total == 11U);
    REQUIRE(a.state.plants.size() == 1U);
    CHECK(a.state.plants.front().biomass > 100U);
}
TEST_CASE("Daily ecology rejects skipped and repeated world days")
{
    Fixture f;
    CHECK_FALSE(
        advance_ecology_day(f.state, f.catalog, f.geography, f.climate, 2U, WorldSeason::spring));
    REQUIRE(
        advance_ecology_day(f.state, f.catalog, f.geography, f.climate, 1U, WorldSeason::spring));
    CHECK_FALSE(
        advance_ecology_day(f.state, f.catalog, f.geography, f.climate, 1U, WorldSeason::spring));
}
