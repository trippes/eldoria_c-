#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/resources/gy09_global_daily_barrier.hpp"
#include "eldoria/simulation/ecology_simulation.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace eldoria;

namespace
{
struct Fixture final
{
    generation::GenerationConfiguration configuration{
        generation::GenerationSeed{4242},
        {world::WorldId{7}, {{0, 0}, {128, 64}}, {1, 1}},
        1,
        "gy09.global-barrier",
        {1, 0, 0}};
    generation::MacroGeographyConfiguration macro_configuration{};
    generation::GenerationContext generation_context{configuration};
    generation::MacroGeography geography;
    generation::ClimateBiomes climate;
    ecology::SpeciesCatalog species;
    resources::NaturalResourceWorld resource_world;
    ecology::EcologyState ecology_state;
    simulation::WorldCalendarDefinition calendar_definition;
    simulation::WorldCalendar calendar;

    Fixture()
        : macro_configuration{make_macro_configuration()}, geography{generate_geography()},
          climate{generate_climate()}, species{generate_species()},
          resource_world{generate_resources()}, calendar_definition{load_calendar()},
          calendar{calendar_definition, {0, 2500, 1, 1, 0, 0, 0, 0}}
    {
        ecology_state.macro_columns = geography.columns;
        ecology_state.macro_rows = geography.rows;
    }

    static generation::MacroGeographyConfiguration make_macro_configuration()
    {
        generation::MacroGeographyConfiguration config;
        config.columns = 32;
        config.rows = 16;
        config.target_land_fraction_ppm = 400000;
        config.minimum_major_landmasses = 2;
        config.maximum_major_landmasses = 16;
        config.minimum_major_landmass_samples = 32;
        config.minimum_island_samples = 4;
        config.elevation_amplitude = 10000;
        config.mountain_threshold_ppm = 700000;
        config.memory_budget_bytes = 64U * 1024U * 1024U;
        return config;
    }

    generation::MacroGeography generate_geography()
    {
        auto result = generation::generate_macro_geography(configuration, macro_configuration);
        if (!result)
            throw std::runtime_error{result.error().message};
        auto stored = generation_context.put_output("macro_geography", result.value());
        if (!stored)
            throw std::runtime_error{stored.error().message};
        return std::move(result.value());
    }

    generation::ClimateBiomes generate_climate()
    {
        auto result = generation::generate_climate_biomes(generation_context, macro_configuration,
                                                          generation::ClimateConfig{});
        if (!result)
            throw std::runtime_error{result.error().message};
        return std::move(result.value());
    }

    ecology::SpeciesCatalog generate_species()
    {
        auto result = ecology::generate_species_catalog(configuration.seed.value());
        if (!result)
            throw std::runtime_error{result.error().message};
        return std::move(result.value());
    }

    resources::NaturalResourceWorld generate_resources()
    {
        resources::NaturalResourcesGenerationStage stage;
        auto result = stage.execute(generation_context);
        if (!result)
            throw std::runtime_error{result.error().message};
        auto output = generation_context.output<resources::NaturalResourceWorld>(
            resources::resource_generation_output_key);
        if (!output)
            throw std::runtime_error{output.error().message};
        return output.value().get();
    }

    static simulation::WorldCalendarDefinition load_calendar()
    {
        const auto path = std::filesystem::path{ELDORIA_SOURCE_DIR} /
                          "content/calendars/eldoria.standard.v1.calendar";
        std::ifstream input{path};
        if (!input)
            throw std::runtime_error{"Could not open standard calendar"};
        return simulation::load_world_calendar_definition(input);
    }
};
} // namespace

TEST_CASE("GY-07 and GY-08 daily state publishes atomically at the global barrier")
{
    Fixture fixture;
    const auto original_ecology = fixture.ecology_state;
    const auto original_resource_hash = fixture.resource_world.canonical_hash;
    const auto ticks = fixture.calendar.ticks_per_day();

    auto failed = resources::advance_gy09_global_daily_barrier(
        fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, ticks, ticks,
        [](const resources::NaturalResourceWorld &, std::uint64_t, simulation::WorldSeason)
        {
            return core::Result<std::vector<resources::ResourceDailyDelta>>::failure(
                {core::ErrorCode::invalid_state, "injected resource provider failure"});
        });
    CHECK_FALSE(failed);
    CHECK(fixture.ecology_state == original_ecology);
    CHECK(fixture.resource_world.canonical_hash == original_resource_hash);
    CHECK(fixture.resource_world.last_processed_day == 0);

    REQUIRE(resources::advance_gy09_global_daily_barrier(
        fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, ticks, ticks,
        [](const resources::NaturalResourceWorld &, std::uint64_t, simulation::WorldSeason)
        { return core::Result<std::vector<resources::ResourceDailyDelta>>::success({}); }));
    CHECK(fixture.ecology_state.last_processed_day == 1);
    CHECK(fixture.resource_world.last_processed_day == 1);
    const auto committed_hash = fixture.resource_world.canonical_hash;

    REQUIRE(resources::advance_gy09_global_daily_barrier(
        fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, ticks, ticks,
        [](const resources::NaturalResourceWorld &, std::uint64_t, simulation::WorldSeason)
        {
            return core::Result<std::vector<resources::ResourceDailyDelta>>::success({});
        }));
    CHECK(fixture.resource_world.canonical_hash == committed_hash);
}

TEST_CASE("Global daily barrier replays every missed day in canonical order")
{
    Fixture fixture;
    std::vector<std::uint64_t> days;
    const auto ticks = fixture.calendar.ticks_per_day();
    REQUIRE(resources::advance_gy09_global_daily_barrier(
        fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, ticks, ticks * 3U,
        [&days](const resources::NaturalResourceWorld &, std::uint64_t day, simulation::WorldSeason)
        {
            days.push_back(day);
            return core::Result<std::vector<resources::ResourceDailyDelta>>::success({});
        }));
    CHECK(days == std::vector<std::uint64_t>{1, 2, 3});
    CHECK(fixture.ecology_state.last_processed_day == 3);
    CHECK(fixture.resource_world.last_processed_day == 3);
}

TEST_CASE("Global barrier rejects split GY-07 or GY-08 daily registrations")
{
    Fixture fixture;
    simulation::SimulationPipeline pipeline;
    const auto ticks = fixture.calendar.ticks_per_day();
    REQUIRE(simulation::register_ecology_daily_system(pipeline, fixture.ecology_state,
                                                      fixture.species, fixture.geography,
                                                      fixture.climate, fixture.calendar, ticks));
    const auto result = resources::register_gy09_global_daily_barrier(
        pipeline, fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, ticks);
    CHECK_FALSE(result);
    CHECK(pipeline.registered_system_order().size() == 1);
}

TEST_CASE("Global daily barrier rejects restored GY-07/GY-08 cursor disagreement")
{
    Fixture fixture;
    fixture.ecology_state.last_processed_day = 1;
    const auto ecology_before = fixture.ecology_state;
    const auto resource_hash_before = fixture.resource_world.canonical_hash;
    const auto result = resources::advance_gy09_global_daily_barrier(
        fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, fixture.calendar.ticks_per_day(),
        fixture.calendar.ticks_per_day() * 2U);
    CHECK_FALSE(result);
    CHECK(fixture.ecology_state == ecology_before);
    CHECK(fixture.resource_world.last_processed_day == 0);
    CHECK(fixture.resource_world.canonical_hash == resource_hash_before);
}

TEST_CASE("Global daily barrier uses the season of each completed calendar day")
{
    Fixture fixture;
    std::vector<std::pair<std::uint64_t, simulation::WorldSeason>> observed;
    const auto ticks = fixture.calendar.ticks_per_day();
    REQUIRE(resources::advance_gy09_global_daily_barrier(
        fixture.ecology_state, fixture.resource_world, fixture.species, fixture.geography,
        fixture.climate, fixture.calendar, ticks, ticks * 91U,
        [&observed](const resources::NaturalResourceWorld &, std::uint64_t day,
                    simulation::WorldSeason season)
        {
            if (day == 90U || day == 91U)
                observed.emplace_back(day, season);
            return core::Result<std::vector<resources::ResourceDailyDelta>>::success({});
        }));
    REQUIRE(observed.size() == 2);
    CHECK(observed[0].first == 90U);
    CHECK(observed[0].second == simulation::WorldSeason::spring);
    CHECK(observed[1].first == 91U);
    CHECK(observed[1].second == simulation::WorldSeason::summer);
}
