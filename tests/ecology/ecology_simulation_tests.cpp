#include "eldoria/simulation/ecology_simulation.hpp"
#include "eldoria/simulation/scheduled_event_pipeline.hpp"
#include "eldoria/simulation/simulation_scheduler.hpp"
#include "eldoria/simulation/time_skip_controller.hpp"
#include "eldoria/simulation/world_clock.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <numeric>
#include <string>
using namespace eldoria::ecology;
using namespace eldoria::simulation;
namespace generation = eldoria::generation;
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
        state.plants.push_back({0U, PlantSpeciesId{11U}, 100000U, 75000U, 100U, 0U, 0U, 0U,
                                HabitatSuitability{SuitabilityClass::optimal, ecology_scale}});
        state.populations.push_back({PopulationId{101U}, 0U, AnimalSpeciesId{22U}, 10U, 100U, 0U,
                                     0U, 0U, 0U,
                                     HabitatSuitability{SuitabilityClass::optimal, ecology_scale}});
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

TEST_CASE("Plant biomass spreads only to suitable adjacent macro samples")
{
    Fixture f;
    f.catalog.plants.front().growth_rate_ppm = 0U;
    f.catalog.plants.front().spread_rate_ppm = 500000U;
    f.catalog.animals.front().food_demand_ppm = 0U;
    f.catalog.animals.front().reproduction_rate_ppm = 0U;
    f.catalog.animals.front().spread_rate_ppm = 0U;
    REQUIRE(
        advance_ecology_day(f.state, f.catalog, f.geography, f.climate, 1U, WorldSeason::spring));
    REQUIRE(f.state.plants.size() == 2U);
    CHECK(f.state.plants[0].sample_index == 0U);
    CHECK(f.state.plants[1].sample_index == 1U);
    CHECK(f.state.plants[0].biomass == 50U);
    CHECK(f.state.plants[1].biomass == 50U);
}
TEST_CASE("Predation consumes only explicitly catalogued prey species")
{
    Fixture f;
    f.catalog.animals.front().food_demand_ppm = 0U;
    f.catalog.animals.front().reproduction_rate_ppm = 0U;
    f.catalog.animals.front().spread_rate_ppm = 0U;
    AnimalSpecies predator{};
    predator.id = AnimalSpeciesId{33U};
    predator.trophic_role = TrophicRole::carnivore;
    predator.temperature_min_ppm = 0U;
    predator.temperature_max_ppm = ecology_scale;
    predator.moisture_min_ppm = 0U;
    predator.moisture_max_ppm = ecology_scale;
    predator.habitat_preference_mask = f.catalog.animals.front().habitat_preference_mask;
    predator.food_demand_ppm = ecology_scale;
    predator.carrying_need_ppm = 100000U;
    predator.prey_species.push_back(AnimalSpeciesId{22U});
    f.catalog.animals.push_back(predator);
    f.state.populations.push_back(
        {PopulationId{102U}, 0U, AnimalSpeciesId{33U}, 1U, 10U, 0U, 0U, 0U, 0U});
    f.catalog.canonical_hash = species_catalog_hash(f.catalog);
    REQUIRE(
        advance_ecology_day(f.state, f.catalog, f.geography, f.climate, 1U, WorldSeason::spring));
    const auto prey =
        std::find_if(f.state.populations.begin(), f.state.populations.end(),
                     [](const auto &p) { return p.species_id == AnimalSpeciesId{22U}; });
    REQUIRE(prey != f.state.populations.end());
    CHECK(prey->count == 9U);
}
TEST_CASE("Registered ecology system advances only on WorldClock day boundaries")
{
    Fixture f;
    WorldCalendarDefinition definition{};
    definition.id = "gy07-test-calendar";
    for (unsigned i = 0; i < 12U; ++i)
        definition.months.push_back({"Month" + std::to_string(i + 1U)});
    for (unsigned i = 0; i < 30U; ++i)
        definition.day_names.push_back("Day" + std::to_string(i + 1U));
    definition.seasons = {{WorldSeason::spring, "Spring", 1U, 3U},
                          {WorldSeason::summer, "Summer", 4U, 6U},
                          {WorldSeason::autumn, "Autumn", 7U, 9U},
                          {WorldSeason::winter, "Winter", 10U, 12U}};
    WorldCalendar calendar{definition, WorldCalendarEpoch{}};
    SimulationPipeline pipeline;
    REQUIRE(register_ecology_daily_system(pipeline, f.state, f.catalog, f.geography, f.climate,
                                          calendar, definition.ticks_per_day()));
    const auto ticks = definition.ticks_per_day();
    auto before = pipeline.execute_tick({ticks - 2U, ticks - 1U, SimulationStep{1U}});
    REQUIRE(before.succeeded());
    CHECK(f.state.last_processed_day == 0U);
    auto boundary = pipeline.execute_tick({ticks - 1U, ticks, SimulationStep{1U}});
    REQUIRE(boundary.succeeded());
    CHECK(f.state.last_processed_day == 1U);
}

TEST_CASE("Ecology completes a deterministic 360-day seasonal run")
{
    Fixture first;
    Fixture second;
    for (std::uint64_t day = 1U; day <= 360U; ++day)
    {
        const auto season = static_cast<WorldSeason>((day - 1U) / 90U);
        REQUIRE(advance_ecology_day(first.state, first.catalog, first.geography, first.climate, day,
                                    season));
        REQUIRE(advance_ecology_day(second.state, second.catalog, second.geography, second.climate,
                                    day, season));
        REQUIRE(validate_ecology_state(first.state));
    }
    CHECK(first.state.last_processed_day == 360U);
    CHECK(ecology_state_hash(first.state) == ecology_state_hash(second.state));
    CHECK(first.state == second.state);
}

TEST_CASE("Runtime daily schedule matches canonical sequential stepping over 360 days")
{
    Fixture direct;
    Fixture scheduled;
    WorldCalendarDefinition definition{};
    definition.id = "gy07-schedule-calendar";
    for (unsigned i = 0; i < 12U; ++i)
        definition.months.push_back({"Month" + std::to_string(i + 1U)});
    for (unsigned i = 0; i < 30U; ++i)
        definition.day_names.push_back("Day" + std::to_string(i + 1U));
    definition.seasons = {{WorldSeason::spring, "Spring", 1U, 3U},
                          {WorldSeason::summer, "Summer", 4U, 6U},
                          {WorldSeason::autumn, "Autumn", 7U, 9U},
                          {WorldSeason::winter, "Winter", 10U, 12U}};
    WorldCalendar calendar{definition, WorldCalendarEpoch{}};
    SimulationPipeline pipeline;
    constexpr std::uint64_t compressed_test_ticks_per_day = 60U;
    REQUIRE(register_ecology_daily_system(pipeline, scheduled.state, scheduled.catalog,
                                          scheduled.geography, scheduled.climate, calendar,
                                          compressed_test_ticks_per_day));
    for (std::uint64_t day = 1U; day <= 360U; ++day)
        REQUIRE(advance_ecology_day(direct.state, direct.catalog, direct.geography, direct.climate,
                                    day, WorldSeason::spring));
    for (std::uint64_t tick = 1U; tick <= 360U * compressed_test_ticks_per_day; ++tick)
    {
        const auto result = pipeline.execute_tick({tick - 1U, tick, SimulationStep{1U}});
        REQUIRE(result.succeeded());
    }
    CHECK(scheduled.state == direct.state);
    CHECK(ecology_state_hash(scheduled.state) == ecology_state_hash(direct.state));
}

TEST_CASE("Ecology daily cadence is identical through a 360-day Runtime time skip")
{
    Fixture direct;
    Fixture skipped;
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    WorldCalendarDefinition definition{};
    definition.id = "gy07-runtime-time-skip-calendar";
    for (unsigned i = 0; i < 12U; ++i)
        definition.months.push_back({"Month" + std::to_string(i + 1U)});
    for (unsigned i = 0; i < 30U; ++i)
        definition.day_names.push_back("Day" + std::to_string(i + 1U));
    definition.seasons = {{WorldSeason::spring, "Spring", 1U, 3U},
                          {WorldSeason::summer, "Summer", 4U, 6U},
                          {WorldSeason::autumn, "Autumn", 7U, 9U},
                          {WorldSeason::winter, "Winter", 10U, 12U}};
    WorldCalendar calendar{definition, WorldCalendarEpoch{}};

    constexpr std::uint64_t ticks_per_test_day = 60U;
    REQUIRE(register_ecology_daily_system(pipeline, skipped.state, skipped.catalog,
                                          skipped.geography, skipped.climate, calendar,
                                          ticks_per_test_day));
    for (std::uint64_t day = 1U; day <= 360U; ++day)
        REQUIRE(advance_ecology_day(direct.state, direct.catalog, direct.geography, direct.climate,
                                    day, WorldSeason::spring));

    const auto result =
        controller.execute(TimeSkipRequest{0U, 360U * ticks_per_test_day, "gy07.ecology.360-day"});
    REQUIRE(result.status == TimeSkipStatus::completed);
    CHECK(clock.now() == 360U * ticks_per_test_day);
    CHECK(skipped.state.last_processed_day == 360U);
    CHECK(skipped.state == direct.state);
    CHECK(ecology_state_hash(skipped.state) == ecology_state_hash(direct.state));
}
