#include "eldoria/ecology/species_catalog.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/simulation/regional_execution.hpp"
#include "eldoria/simulation/world_definition.hpp"
#include "eldoria/world/geography_ids.hpp"
#include "eldoria/world/geography_records.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace generation = ::eldoria::generation;
namespace ecology = ::eldoria::ecology;
namespace world = ::eldoria::world;

using namespace eldoria::simulation;
TEST_CASE("LOD policy promotes critical and interactive work")
{
    RegionalLodDecision d;
    d.requested_lod = SimulationLod::low;
    REQUIRE(select_regional_lod(d));
    CHECK(select_regional_lod(d).value() == SimulationLod::low);
    d.direct_interaction = true;
    CHECK(select_regional_lod(d).value() == SimulationLod::high);
    d.direct_interaction = false;
    d.critical_event_pending = true;
    CHECK(select_regional_lod(d).value() == SimulationLod::high);
    d.critical_event_pending = false;
    d.catch_up_backlog_exceeds_budget = true;
    CHECK(select_regional_lod(d).value() == SimulationLod::low);
    d.policy_version = 0;
    CHECK_FALSE(select_regional_lod(d));
}
TEST_CASE("LOD system capability resolution fails closed")
{
    RegionalSystemCapability c{
        "ecology.daily", RegionalExecutionCapability::exact_sequential, 1, 1, 0, false, false};
    REQUIRE(resolve_regional_execution_mode(c, SimulationLod::high));
    REQUIRE(resolve_regional_execution_mode(c, SimulationLod::medium));
    REQUIRE(resolve_regional_execution_mode(c, SimulationLod::low));
    c.capability = RegionalExecutionCapability::exact_batched;
    CHECK_FALSE(resolve_regional_execution_mode(c, SimulationLod::medium));
    c.canonical_parity_verified = true;
    REQUIRE(resolve_regional_execution_mode(c, SimulationLod::medium));
    CHECK_FALSE(resolve_regional_execution_mode(c, SimulationLod::low));
    c.capability = RegionalExecutionCapability::deferred_exact_catch_up;
    REQUIRE(resolve_regional_execution_mode(c, SimulationLod::low));
    CHECK_FALSE(resolve_regional_execution_mode(c, SimulationLod::high));
}

namespace
{
std::shared_ptr<const WorldDefinition> test_calendar_definition()
{
    const auto path = std::filesystem::path{ELDORIA_SOURCE_DIR} /
                      "content/calendars/eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input)
        throw std::runtime_error{"Could not open standard calendar"};
    return std::make_shared<const WorldDefinition>(load_world_calendar_definition(input));
}

std::shared_ptr<const Gy09WorldContext> test_gy09_context()
{
    generation::GenerationConfiguration config{generation::GenerationSeed{4242},
                                               {world::WorldId{7}, {{0, 0}, {128, 64}}, {1, 1}},
                                               1,
                                               "gy09.regional-execution.test",
                                               {1, 0, 0}};
    generation::MacroGeographyConfiguration macro_config;
    macro_config.columns = 32;
    macro_config.rows = 16;
    macro_config.target_land_fraction_ppm = 400000;
    macro_config.minimum_major_landmasses = 2;
    macro_config.maximum_major_landmasses = 16;
    macro_config.minimum_major_landmass_samples = 32;
    macro_config.minimum_island_samples = 4;
    macro_config.elevation_amplitude = 10000;
    macro_config.mountain_threshold_ppm = 700000;
    macro_config.memory_budget_bytes = 64U * 1024U * 1024U;
    generation::GenerationContext generation_context{config};
    auto macro = generation::generate_macro_geography(config, macro_config);
    if (!macro)
        throw std::runtime_error{macro.error().message};
    auto stored = generation_context.put_output("macro_geography", macro.value());
    if (!stored)
        throw std::runtime_error{stored.error().message};
    auto climate = generation::generate_climate_biomes(generation_context, macro_config,
                                                       generation::ClimateConfig{});
    if (!climate)
        throw std::runtime_error{climate.error().message};
    auto species = ecology::generate_species_catalog(config.seed.value());
    if (!species)
        throw std::runtime_error{species.error().message};

    auto geography_world = std::make_shared<const world::WorldDefinition>(config.world_definition);
    const auto bounds = geography_world->bounds;
    const world::ContinentRecord continent{{1}, geography_world->id, bounds};
    const world::GeographicRegionRecord region{{1}, continent.id, bounds};
    const world::LocalAreaRecord left{{1}, region.id, {{0, 0}, {64, 64}}};
    const world::LocalAreaRecord right{{2}, region.id, {{64, 0}, {128, 64}}};
    auto association =
        build_local_area_macro_association(*geography_world, macro.value(),
                                           {{geography_world->id, continent, region, left},
                                            {geography_world->id, continent, region, right}});
    if (!association)
        throw std::runtime_error{association.error().message};

    Gy09WorldContextInput input;
    input.geography_world = std::move(geography_world);
    input.simulation_world = test_calendar_definition();
    input.macro_geography =
        std::make_shared<const generation::MacroGeography>(std::move(macro.value()));
    input.climate_biomes =
        std::make_shared<const generation::ClimateBiomes>(std::move(climate.value()));
    input.species_catalog =
        std::make_shared<const ecology::SpeciesCatalog>(std::move(species.value()));
    input.resource_catalog_hash = 1;
    input.association =
        std::make_shared<const LocalAreaMacroAssociation>(std::move(association.value()));
    auto context = Gy09WorldContext::create(std::move(input));
    if (!context)
        throw std::runtime_error{context.error().message};
    return context.value();
}

class PublishedFlagCommit final : public PreparedRegionalSystemCommit
{
  public:
    explicit PublishedFlagCommit(bool &published) : published_{published} {}
    void publish() noexcept override
    {
        published_ = true;
    }

  private:
    bool &published_;
};

class MockRegionalAdapter final : public RegionalSystemAdapter
{
  public:
    MockRegionalAdapter(RegionalSystemCapability capability, bool fail, bool &published,
                        std::vector<std::string> &prepare_order,
                        std::vector<std::uint64_t> write_set = {})
        : capability_{std::move(capability)}, fail_{fail}, published_{published},
          prepare_order_{prepare_order}, write_set_{std::move(write_set)}
    {
    }
    RegionalSystemCapability capability() const override
    {
        return capability_;
    }
    RegionalPrepareResult prepare_catch_up(const RegionalExecutionContext &,
                                           const RegionalCatchUpRange &range,
                                           RegionalSystemExecutionMode mode) override
    {
        prepare_order_.push_back(capability_.system_id);
        last_range = range;
        last_mode = mode;
        if (fail_)
            return RegionalPrepareResult::failure("injected regional prepare failure");
        return RegionalPrepareResult::success(std::make_unique<PublishedFlagCommit>(published_),
                                              write_set_);
    }
    RegionalCatchUpRange last_range{};
    RegionalSystemExecutionMode last_mode{RegionalSystemExecutionMode::exact_sequential};

  private:
    RegionalSystemCapability capability_;
    bool fail_;
    bool &published_;
    std::vector<std::string> &prepare_order_;
    std::vector<std::uint64_t> write_set_;
};

RegionalLifecycleManager catching_up_manager()
{
    RegionalLifecycleRecord record;
    record.world = world::WorldId{7};
    record.local_area = world::LocalAreaId{1};
    auto remote = transition_region_to_remote(record, 0, 0, false);
    if (!remote)
        throw std::runtime_error{remote.error().message};
    auto begun = begin_regional_catch_up(record, 180);
    if (!begun)
        throw std::runtime_error{begun.error().message};
    auto manager = RegionalLifecycleManager::create(world::WorldId{7}, {record});
    if (!manager)
        throw std::runtime_error{manager.error().message};
    return std::move(manager.value());
}
} // namespace

TEST_CASE("Regional catch-up stages all adapters before publishing and preserves continuation")
{
    auto world_context = test_gy09_context();
    auto context = RegionalExecutionContext::create(
        world_context, {world::WorldId{7}, world::LocalAreaId{1}, 180, 3, WorldSeason::spring, 1});
    REQUIRE(context);
    auto lifecycle = catching_up_manager();
    bool published_a = false;
    bool published_b = false;
    std::vector<std::string> order;
    RegionalSystemAdapterRegistry mismatched_policy_registry;
    REQUIRE(mismatched_policy_registry.register_adapter(std::make_shared<MockRegionalAdapter>(
        RegionalSystemCapability{"a.ecology", RegionalExecutionCapability::exact_sequential, 1, 2},
        false, published_a, order)));
    const RegionalCatchUpRange first_batch{1, 60, 1, WorldSeason::spring, 1};
    CHECK_FALSE(RegionalCatchUpCoordinator::prepare_and_commit(lifecycle, context.value(),
                                                               mismatched_policy_registry,
                                                               SimulationLod::medium, first_batch));
    CHECK_FALSE(published_a);
    order.clear();

    RegionalSystemAdapterRegistry invalid_write_registry;
    REQUIRE(invalid_write_registry.register_adapter(std::make_shared<MockRegionalAdapter>(
        RegionalSystemCapability{"a.ecology", RegionalExecutionCapability::exact_sequential}, false,
        published_a, order, std::vector<std::uint64_t>{999999})));
    CHECK_FALSE(RegionalCatchUpCoordinator::prepare_and_commit(
        lifecycle, context.value(), invalid_write_registry, SimulationLod::medium, first_batch));
    CHECK_FALSE(published_a);
    const auto *after_invalid_write = lifecycle.find(world::LocalAreaId{1});
    REQUIRE(after_invalid_write != nullptr);
    CHECK(after_invalid_write->next_catch_up_tick == 1);
    order.clear();

    RegionalSystemAdapterRegistry registry;
    REQUIRE(registry.register_adapter(std::make_shared<MockRegionalAdapter>(
        RegionalSystemCapability{"a.ecology", RegionalExecutionCapability::exact_sequential}, false,
        published_a, order)));
    REQUIRE(registry.register_adapter(std::make_shared<MockRegionalAdapter>(
        RegionalSystemCapability{"b.regional", RegionalExecutionCapability::exact_sequential}, true,
        published_b, order)));

    const auto failed = RegionalCatchUpCoordinator::prepare_and_commit(
        lifecycle, context.value(), registry, SimulationLod::medium, first_batch);
    CHECK_FALSE(failed);
    CHECK(order == std::vector<std::string>{"a.ecology", "b.regional"});
    CHECK_FALSE(published_a);
    CHECK_FALSE(published_b);
    const auto *unchanged = lifecycle.find(world::LocalAreaId{1});
    REQUIRE(unchanged != nullptr);
    CHECK(unchanged->next_catch_up_tick == 1);
    CHECK(unchanged->last_committed_world_tick == 0);

    order.clear();
    RegionalSystemAdapterRegistry successful_registry;
    REQUIRE(successful_registry.register_adapter(std::make_shared<MockRegionalAdapter>(
        RegionalSystemCapability{"a.ecology", RegionalExecutionCapability::exact_sequential}, false,
        published_a, order)));
    REQUIRE(successful_registry.register_adapter(std::make_shared<MockRegionalAdapter>(
        RegionalSystemCapability{"b.regional", RegionalExecutionCapability::exact_sequential},
        false, published_b, order)));
    REQUIRE(RegionalCatchUpCoordinator::prepare_and_commit(
        lifecycle, context.value(), successful_registry, SimulationLod::medium, first_batch));
    const auto *continued = lifecycle.find(world::LocalAreaId{1});
    REQUIRE(continued != nullptr);
    CHECK(continued->state == RegionalLifecycleState::catching_up);
    CHECK(continued->next_catch_up_tick == 61);
    CHECK(continued->last_committed_world_day == 1);
    CHECK(published_a);
    CHECK(published_b);

    published_a = false;
    published_b = false;
    const RegionalCatchUpRange final_batch{61, 180, 3, WorldSeason::spring, 1};
    REQUIRE(RegionalCatchUpCoordinator::prepare_and_commit(
        lifecycle, context.value(), successful_registry, SimulationLod::medium, final_batch));
    const auto *active = lifecycle.find(world::LocalAreaId{1});
    REQUIRE(active != nullptr);
    CHECK(active->state == RegionalLifecycleState::active);
    CHECK(active->last_committed_world_tick == 180);
    CHECK(active->last_committed_world_day == 3);
}
