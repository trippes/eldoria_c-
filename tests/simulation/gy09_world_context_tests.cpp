#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/resources/natural_resources.hpp"
#include "eldoria/simulation/persistence/gy09_world_session.hpp"
#include "eldoria/simulation/regional_execution_context.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace eldoria;
using namespace eldoria::simulation;
using namespace eldoria::simulation::persistence;

namespace
{

generation::GenerationConfiguration configuration(std::uint64_t seed = 4242)
{
    return {generation::GenerationSeed{seed},
            {world::WorldId{7}, {{0, 0}, {128, 64}}, {1, 1}},
            1,
            "gy09.context.test",
            {1, 0, 0}};
}

generation::MacroGeographyConfiguration macro_configuration()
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
    config.memory_budget_bytes = static_cast<std::uint64_t>(64U) * 1024U * 1024U;
    return config;
}

std::shared_ptr<const WorldDefinition> simulation_definition()
{
    const auto path =
        std::string{ELDORIA_SOURCE_DIR} + "/content/calendars/eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input)
    {
        throw std::runtime_error{"Could not open standard calendar"};
    }
    return std::make_shared<const WorldDefinition>(load_world_calendar_definition(input));
}

SaveGame initial_save()
{
    SaveGame save;
    save.calendar_definition_id = "eldoria.standard";
    save.calendar_definition_version = 1;
    save.world_tick = 0;
    save.calendar_year = 2500;
    save.month = 3;
    save.day = 4;
    return save;
}

core::Result<std::shared_ptr<const Gy09WorldContext>>
make_context(const std::shared_ptr<const WorldDefinition> &simulation_world,
             std::uint64_t seed = 4242,
             std::uint64_t resource_catalog_hash = resources::resource_catalog_canonical_hash())
{
    const auto generation_config = configuration(seed);
    const auto macro_config = macro_configuration();
    generation::GenerationContext generation_context{generation_config};

    auto macro = generation::generate_macro_geography(generation_config, macro_config);
    if (!macro)
    {
        return core::Result<std::shared_ptr<const Gy09WorldContext>>::failure(macro.error());
    }
    const auto put_macro = generation_context.put_output("macro_geography", macro.value());
    if (!put_macro)
    {
        return core::Result<std::shared_ptr<const Gy09WorldContext>>::failure(put_macro.error());
    }

    auto climate = generation::generate_climate_biomes(generation_context, macro_config,
                                                       generation::ClimateConfig{});
    if (!climate)
    {
        return core::Result<std::shared_ptr<const Gy09WorldContext>>::failure(climate.error());
    }

    auto species = ecology::generate_species_catalog(generation_config.seed.value());
    if (!species)
    {
        return core::Result<std::shared_ptr<const Gy09WorldContext>>::failure(species.error());
    }

    auto geography_world =
        std::make_shared<const world::WorldDefinition>(generation_config.world_definition);
    const auto bounds = geography_world->bounds;
    const world::ContinentRecord continent{{1}, geography_world->id, bounds};
    const world::GeographicRegionRecord region{{1}, continent.id, bounds};
    const world::LocalAreaRecord left_local_area{{1}, region.id, {{0, 0}, {64, 64}}};
    const world::LocalAreaRecord right_local_area{{2}, region.id, {{64, 0}, {128, 64}}};
    auto association = build_local_area_macro_association(
        *geography_world, macro.value(),
        {{geography_world->id, continent, region, left_local_area},
         {geography_world->id, continent, region, right_local_area}});
    if (!association)
    {
        return core::Result<std::shared_ptr<const Gy09WorldContext>>::failure(association.error());
    }

    Gy09WorldContextInput input;
    input.geography_world = std::move(geography_world);
    input.simulation_world = simulation_world;
    input.macro_geography =
        std::make_shared<const generation::MacroGeography>(std::move(macro.value()));
    input.climate_biomes =
        std::make_shared<const generation::ClimateBiomes>(std::move(climate.value()));
    input.species_catalog =
        std::make_shared<const ecology::SpeciesCatalog>(std::move(species.value()));
    input.resource_catalog_hash = resource_catalog_hash;
    input.association =
        std::make_shared<const LocalAreaMacroAssociation>(std::move(association.value()));
    return Gy09WorldContext::create(std::move(input));
}

} // namespace

TEST_CASE("GY-09 context participant survives snapshot and staged restore")
{
    const auto simulation_world = simulation_definition();
    auto context = make_context(simulation_world);
    REQUIRE(context);
    REQUIRE(context.value()->composition_fingerprint() != 0);
    CHECK(context.value()->world_id().value == 7);

    Gy09WorldSessionSlot slot;
    auto session = WorldSession::restore(simulation_world, initial_save(), EventHandlerRegistry{},
                                         ActionDefinitionRegistry{});
    const auto set = slot.set(std::move(session), context.value());
    REQUIRE(set);
    REQUIRE(slot.get() != nullptr);

    const auto path =
        std::filesystem::temp_directory_path() / "eldoria_gy09_context_roundtrip.save";
    slot.save(path);
    const auto *previous_active = slot.get();

    slot.load(path, context.value(), EventHandlerRegistry{}, ActionDefinitionRegistry{});
    REQUIRE(slot.get() != nullptr);
    CHECK(slot.get()->world().world_clock().now() == 0);

    const auto restored_save = slot.get()->snapshot();
    const auto participant = std::find_if(
        restored_save.participants.begin(), restored_save.participants.end(),
        [](const auto &state) { return state.participant_id == "eldoria.gy09.context"; });
    REQUIRE(participant != restored_save.participants.end());
    CHECK(participant->required);
    CHECK(participant->schema_version == 2);
    CHECK(participant->payload.size() == 56);

    std::filesystem::remove(path);
}

TEST_CASE("GY-09 restore rejects mismatched artifacts without replacing the active session")
{
    const auto simulation_world = simulation_definition();
    auto context = make_context(simulation_world);
    auto mismatched_context = make_context(simulation_world, 4243);
    auto mismatched_resource_catalog = make_context(
        simulation_world, 4242, resources::resource_catalog_canonical_hash() + 1U);
    REQUIRE(context);
    REQUIRE(mismatched_context);
    REQUIRE(mismatched_resource_catalog);
    CHECK(mismatched_resource_catalog.value()->composition_fingerprint() !=
          context.value()->composition_fingerprint());

    Gy09WorldSessionSlot slot;
    auto session = WorldSession::restore(simulation_world, initial_save(), EventHandlerRegistry{},
                                         ActionDefinitionRegistry{});
    REQUIRE(slot.set(std::move(session), context.value()));

    const auto path = std::filesystem::temp_directory_path() / "eldoria_gy09_context_mismatch.save";
    slot.save(path);
    const auto *previous_active = slot.get();

    CHECK_THROWS(slot.load(path, mismatched_context.value(), EventHandlerRegistry{},
                           ActionDefinitionRegistry{}));
    CHECK(slot.get() == previous_active);

    auto incomplete = slot.get()->snapshot();
    std::erase_if(incomplete.participants,
                  [](const auto &state) { return state.participant_id == "eldoria.gy09.context"; });
    const auto missing_path =
        std::filesystem::temp_directory_path() / "eldoria_gy09_context_missing.save";
    write_atomic(missing_path, incomplete);

    CHECK_THROWS(slot.load(missing_path, context.value(), EventHandlerRegistry{},
                           ActionDefinitionRegistry{}));
    CHECK(slot.get() == previous_active);

    std::filesystem::remove(path);
    std::filesystem::remove(missing_path);
}

TEST_CASE("GY-09 composition rejects a different simulation definition instance")
{
    const auto context_definition = simulation_definition();
    const auto session_definition = simulation_definition();
    auto context = make_context(context_definition);
    REQUIRE(context);

    auto session = WorldSession::restore(session_definition, initial_save(), EventHandlerRegistry{},
                                         ActionDefinitionRegistry{});
    const auto composition = Gy09WorldSession::create(std::move(session), context.value());

    REQUIRE_FALSE(composition);
}

TEST_CASE("GY-09 regional execution context enforces LocalArea write ownership")
{
    const auto simulation_world = simulation_definition();
    auto context = make_context(simulation_world);
    REQUIRE(context);

    const auto regional = RegionalExecutionContext::create(
        context.value(), {{7}, {1}, 1200, 5, WorldSeason::summer, 1});
    REQUIRE(regional);
    CHECK(regional.value().world_id().value == 7);
    CHECK(regional.value().local_area_id().value == 1);
    CHECK(regional.value().target_world_tick() == 1200);
    CHECK(regional.value().completed_world_day() == 5);
    CHECK(regional.value().season() == WorldSeason::summer);
    CHECK(regional.value().owned_sample_indices().size() == 256);
    CHECK(regional.value().can_write_sample(0));
    CHECK(regional.value().can_write_sample(495));
    CHECK_FALSE(regional.value().can_write_sample(16));

    const std::vector<std::uint64_t> owned_write_set{495, 0, 15};
    CHECK(regional.value().validate_write_set(owned_write_set));
    const std::vector<std::uint64_t> foreign_write_set{0, 16};
    CHECK_FALSE(regional.value().validate_write_set(foreign_write_set));
    const std::vector<std::uint64_t> duplicate_write_set{0, 0};
    CHECK_FALSE(regional.value().validate_write_set(duplicate_write_set));
}

TEST_CASE("GY-09 regional execution context rejects foreign world and unowned LocalArea")
{
    const auto simulation_world = simulation_definition();
    auto context = make_context(simulation_world);
    REQUIRE(context);

    CHECK_FALSE(RegionalExecutionContext::create(context.value(),
                                                 {{8}, {1}, 0, 0, WorldSeason::spring, 1}));
    CHECK_FALSE(RegionalExecutionContext::create(context.value(),
                                                 {{7}, {3}, 0, 0, WorldSeason::spring, 1}));
    CHECK_FALSE(RegionalExecutionContext::create(context.value(),
                                                 {{7}, {1}, 0, 0, WorldSeason::spring, 0}));
    CHECK_FALSE(RegionalExecutionContext::create(
        context.value(), {{7}, {1}, 0, 0, static_cast<WorldSeason>(255), 1}));
}
