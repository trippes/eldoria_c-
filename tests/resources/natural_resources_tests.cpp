#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/generation/generation_graph.hpp"
#include "eldoria/resources/natural_resources.hpp"
#include "eldoria/resources/natural_resources_persistence.hpp"
#include "eldoria/simulation/persistence/world_session.hpp"
#include "eldoria/simulation/world_calendar.hpp"
#include "eldoria/simulation/world_definition.hpp"
#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>
using namespace eldoria;
namespace
{
generation::GenerationConfiguration cfg(std::uint64_t seed)
{
    return {generation::GenerationSeed{seed},
            {world::WorldId{7U}, {{0, 0}, {128, 64}}, {1, 1}},
            1U,
            "gy08.test",
            {1, 0, 0}};
}
simulation::WorldCalendarDefinition standard_calendar()
{
    const auto root = std::filesystem::path{ELDORIA_SOURCE_DIR};
    const auto path = root / "content" / "calendars" / "eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input)
        throw std::runtime_error{"Could not open standard Eldoria calendar"};
    return simulation::load_world_calendar_definition(input);
}

generation::MacroGeographyConfiguration mc()
{
    generation::MacroGeographyConfiguration c{};
    c.columns = 32;
    c.rows = 16;
    c.target_land_fraction_ppm = 400000;
    c.minimum_major_landmasses = 2;
    c.maximum_major_landmasses = 16;
    c.minimum_major_landmass_samples = 32;
    c.minimum_island_samples = 4;
    c.elevation_amplitude = 10000;
    c.mountain_threshold_ppm = 700000;
    c.memory_budget_bytes = 64U * 1024U * 1024U;
    return c;
}
resources::NaturalResourceWorld make(generation::GenerationContext &ctx)
{
    auto m = mc();
    auto g = generation::generate_macro_geography(ctx.configuration(), m);
    REQUIRE(g);
    REQUIRE(ctx.put_output("macro_geography", g.value()));
    auto c = generation::generate_climate_biomes(ctx, m, generation::ClimateConfig{});
    REQUIRE(c);
    resources::NaturalResourcesGenerationStage stage;
    REQUIRE(stage.execute(ctx));
    auto w = ctx.output<resources::NaturalResourceWorld>(resources::resource_generation_output_key);
    REQUIRE(w);
    return w.value().get();
}
} // namespace
TEST_CASE("Universal catalog contains 48 sorted IDs and blocks unsupported biological providers")
{
    auto &v = resources::resource_catalog();
    REQUIRE(v.size() == 48);
    REQUIRE(resources::resource_catalog_canonical_hash() != 0);
    REQUIRE(resources::resource_catalog_canonical_hash() == 0x5BF1FC6ACC37C51EULL);
    std::vector<std::string_view> ids;
    std::vector<std::uint64_t> numeric;
    int on = 0, off = 0;
    for (auto &d : v)
    {
        ids.push_back(d.canonical_id);
        numeric.push_back(d.id.value);
        REQUIRE(resources::find_resource_type(d.id) == &d);
        if (d.provider == resources::ResourceProviderStatus::active_v1)
            ++on;
        else
            ++off;
    }
    auto sorted = ids;
    std::sort(sorted.begin(), sorted.end());
    REQUIRE(ids == sorted);
    std::sort(numeric.begin(), numeric.end());
    REQUIRE(std::adjacent_find(numeric.begin(), numeric.end()) == numeric.end());
    REQUIRE(on == 34);
    REQUIRE(off == 14);
    REQUIRE(resources::find_resource_type("BIO_FIBER")->provider ==
            resources::ResourceProviderStatus::blocked_missing_ecology_harvest_provider);
}
TEST_CASE("Generation is repeatable per seed and ensures active core/progression resources")
{
    auto c = cfg(4242);
    generation::GenerationContext a{c}, b{c};
    auto x = make(a), y = make(b);
    REQUIRE(x.validate());
    REQUIRE(x.canonical_hash == y.canonical_hash);
    REQUIRE(x.metadata_hash == y.metadata_hash);
    generation::GenerationContext z{cfg(4243)};
    auto q = make(z);
    REQUIRE(x.canonical_hash != q.canonical_hash);
    auto geography = a.output<generation::MacroGeography>("macro_geography");
    REQUIRE(geography);
    for (auto &d : resources::resource_catalog())
        if (d.provider == resources::ResourceProviderStatus::active_v1 &&
            d.access_class != resources::ResourceAccessClass::rare_strategic)
        {
            auto stock = std::find_if(x.stocks.begin(), x.stocks.end(),
                                      [&](const auto &s) { return s.type == d.id; });
            REQUIRE(stock != x.stocks.end());
            const auto &sample = geography.value().get().samples[stock->sample_index];
            if (d.canonical_id == "WATER_SALT")
                REQUIRE_FALSE(sample.is_land);
            else
                REQUIRE(sample.landmass_kind == generation::LandmassKind::major);
        }
    REQUIRE(std::none_of(x.stocks.begin(), x.stocks.end(),
                         [](auto &s)
                         {
                             return resources::find_resource_type(s.type)->category ==
                                    resources::ResourceCategory::biological;
                         }));
}
TEST_CASE("Daily ledger accounts capacity overflow and unmet demand with transactional commit")
{
    generation::GenerationContext c{cfg(55)};
    auto w = make(c);
    REQUIRE_FALSE(w.stocks.empty());
    auto *water = resources::find_resource_type("WATER_FRESH");
    REQUIRE(water);
    auto wi = std::find_if(w.stocks.begin(), w.stocks.end(),
                           [&](const auto &stock) { return stock.type == water->id; });
    REQUIRE(wi != w.stocks.end());
    auto s = *wi;
    auto before = w.canonical_hash;
    auto snapshot_before = w.snapshot_hash;
    auto l = resources::apply_resource_daily_cycle(
        w, {{s.sample_index, s.type, s.capacity_units, s.capacity_units + 100, 100}}, 1);
    REQUIRE(l);
    auto &e = l.value().entries.front();
    REQUIRE(e.capacity_overflow_units == s.amount_units);
    REQUIRE(e.actual_extraction_units == s.capacity_units);
    REQUIRE(e.unfulfilled_demand_units == 100);
    REQUIRE(e.end_units == 0);
    REQUIRE(w.last_processed_day == 1);
    REQUIRE(w.canonical_hash == before);
    REQUIRE(w.snapshot_hash != snapshot_before);
    REQUIRE(w.validate());
    auto snap = w;
    REQUIRE_FALSE(resources::apply_resource_daily_cycle(
        w, {{s.sample_index, s.type, 0, 0, 0}, {s.sample_index, s.type, 0, 0, 0}}, 2));
    REQUIRE(w.canonical_hash == snap.canonical_hash);
}
TEST_CASE("Nonrenewable regeneration and skipped day fail without state mutation")
{
    generation::GenerationContext c{cfg(91)};
    auto w = make(c);
    auto i = std::find_if(w.stocks.begin(), w.stocks.end(),
                          [](auto &s)
                          {
                              return resources::find_resource_type(s.type)->renewability ==
                                     resources::ResourceRenewability::non_renewable;
                          });
    REQUIRE(i != w.stocks.end());
    auto hash = w.canonical_hash;
    REQUIRE_FALSE(
        resources::apply_resource_daily_cycle(w, {{i->sample_index, i->type, 1, 0, 0}}, 1));
    REQUIRE(w.canonical_hash == hash);
    REQUIRE_FALSE(resources::apply_resource_daily_cycle(w, {}, 2));
    REQUIRE(w.last_processed_day == 0);
}
TEST_CASE("Daily resource callback is registered in the world-state phase at day boundaries")
{
    generation::GenerationContext context{cfg(117)};
    auto world = make(context);
    const auto *fresh = resources::find_resource_type("WATER_FRESH");
    REQUIRE(fresh);
    const auto stock = std::find_if(world.stocks.begin(), world.stocks.end(),
                                    [&](const auto &entry) { return entry.type == fresh->id; });
    REQUIRE(stock != world.stocks.end());
    const auto sample = stock->sample_index;
    auto calendar_definition = standard_calendar();
    simulation::WorldCalendar calendar{calendar_definition, {}};
    simulation::SimulationPipeline pipeline;
    std::uint32_t calls = 0;
    REQUIRE(resources::register_resource_daily_system(
        pipeline, world, calendar, calendar_definition.ticks_per_day(),
        [&](std::uint64_t day, simulation::WorldSeason season)
        {
            REQUIRE(day == 1);
            REQUIRE(season == simulation::WorldSeason::spring);
            ++calls;
            return core::Result<std::vector<resources::ResourceDailyDelta>>::success(
                std::vector<resources::ResourceDailyDelta>{{sample, fresh->id, 0, 1, 0}});
        }));
    const auto ticks = calendar_definition.ticks_per_day();
    const auto boundary = pipeline.execute_tick({ticks - 1U, ticks, simulation::SimulationStep{1}});
    REQUIRE(boundary.succeeded());
    REQUIRE(calls == 1);
    REQUIRE(world.last_processed_day == 1);
    const auto non_boundary =
        pipeline.execute_tick({ticks, ticks + 1U, simulation::SimulationStep{1U}});
    REQUIRE(non_boundary.succeeded());
    REQUIRE(calls == 1);
}
TEST_CASE("Natural resource canonical bytes and chunked snapshot participants round-trip")
{
    generation::GenerationContext context{cfg(321)};
    auto original = make(context);
    const auto *fresh_water = resources::find_resource_type("WATER_FRESH");
    REQUIRE(fresh_water);
    auto water_stock =
        std::find_if(original.stocks.begin(), original.stocks.end(),
                     [&](const auto &stock) { return stock.type == fresh_water->id; });
    REQUIRE(water_stock != original.stocks.end());
    REQUIRE(resources::apply_resource_daily_cycle(
        original, {{water_stock->sample_index, fresh_water->id, 100U, 25U, 10U}}, 1U));
    auto bytes = original.canonical_bytes();
    REQUIRE(bytes);
    auto decoded = resources::NaturalResourceWorld::from_canonical_bytes(bytes.value());
    REQUIRE(decoded);
    REQUIRE(decoded.value().canonical_hash == original.canonical_hash);
    REQUIRE(decoded.value().metadata_hash == original.metadata_hash);
    REQUIRE(decoded.value().snapshot_hash == original.snapshot_hash);
    REQUIRE(decoded.value().stocks == original.stocks);
    auto participants = resources::create_natural_resource_snapshot_participants(original, 8192);
    REQUIRE(participants.size() > 2);
    simulation::persistence::SnapshotParticipantRegistry registry;
    resources::register_natural_resource_snapshot_factories(registry);
    auto states = registry.capture(participants);
    auto restored = registry.restore(states);
    auto assembled = resources::assemble_natural_resource_snapshot(restored);
    REQUIRE(assembled);
    REQUIRE(assembled.value().canonical_hash == original.canonical_hash);
    REQUIRE(assembled.value().snapshot_hash == original.snapshot_hash);
    REQUIRE(assembled.value().stocks == original.stocks);
    auto incomplete = states;
    incomplete.pop_back();
    auto partial = registry.restore(incomplete);
    REQUIRE_FALSE(resources::assemble_natural_resource_snapshot(partial));
    auto truncated = bytes.value();
    truncated.pop_back();
    REQUIRE_FALSE(resources::NaturalResourceWorld::from_canonical_bytes(truncated));
}

TEST_CASE("Water catalog rules permit cyclic renewal and forbid salt-water natural depletion")
{
    generation::GenerationContext context{cfg(912)};
    const auto original = make(context);
    const auto *fresh = resources::find_resource_type("WATER_FRESH");
    const auto *salt = resources::find_resource_type("WATER_SALT");
    REQUIRE(fresh);
    REQUIRE(salt);

    const auto find_stock = [&](resources::ResourceTypeId type)
    {
        return std::find_if(original.stocks.begin(), original.stocks.end(),
                            [&](const auto &stock) { return stock.type == type; });
    };
    const auto fresh_stock = find_stock(fresh->id);
    const auto salt_stock = find_stock(salt->id);
    REQUIRE(fresh_stock != original.stocks.end());
    REQUIRE(salt_stock != original.stocks.end());

    auto fresh_world = original;
    const auto fresh_cycle = resources::apply_resource_daily_cycle(
        fresh_world, {{fresh_stock->sample_index, fresh->id, 10U, 0U, 5U}}, 1U);
    REQUIRE(fresh_cycle);
    REQUIRE(fresh_cycle.value().entries.size() == 1U);
    REQUIRE(fresh_cycle.value().entries[0].regeneration_applied_units == 10U);
    REQUIRE(fresh_cycle.value().entries[0].natural_loss_applied_units == 5U);

    auto salt_world = original;
    const auto salt_snapshot_before = salt_world.snapshot_hash;
    REQUIRE_FALSE(resources::apply_resource_daily_cycle(
        salt_world, {{salt_stock->sample_index, salt->id, 10U, 0U, 1U}}, 1U));
    REQUIRE(salt_world.last_processed_day == 0U);
    REQUIRE(salt_world.snapshot_hash == salt_snapshot_before);

    const auto salt_cycle = resources::apply_resource_daily_cycle(
        salt_world, {{salt_stock->sample_index, salt->id, 10U, 0U, 0U}}, 1U);
    REQUIRE(salt_cycle);
    REQUIRE(salt_cycle.value().entries[0].regeneration_applied_units == 10U);
    REQUIRE(salt_cycle.value().entries[0].natural_loss_applied_units == 0U);
}

class GraphProbe final : public generation::GenerationStage
{
  public:
    GraphProbe(std::string id, std::vector<std::string_view> deps)
        : id_{std::move(id)}, deps_{std::move(deps)}
    {
    }
    std::string_view id() const noexcept override
    {
        return id_;
    }
    std::span<const std::string_view> dependencies() const noexcept override
    {
        return deps_;
    }
    core::Result<void> execute(generation::GenerationContext &) const override
    {
        return core::Result<void>::success();
    }

  private:
    std::string id_;
    std::vector<std::string_view> deps_;
};
TEST_CASE("Natural resources is a GenerationGraph stage with explicit upstream dependencies")
{
    generation::GenerationContext context{cfg(808)};
    auto macro_config = mc();
    auto geography = generation::generate_macro_geography(context.configuration(), macro_config);
    REQUIRE(geography);
    REQUIRE(context.put_output("macro_geography", geography.value()));
    auto climate =
        generation::generate_climate_biomes(context, macro_config, generation::ClimateConfig{});
    REQUIRE(climate);
    GraphProbe macro{"macro-geography", {}};
    GraphProbe climate_stage{"climate-biomes", {"macro-geography"}};
    resources::NaturalResourcesGenerationStage resource_stage;
    std::array<const generation::GenerationStage *, 3> stages{&macro, &climate_stage,
                                                              &resource_stage};
    generation::GenerationGraph graph;
    auto report = graph.execute(stages, context);
    REQUIRE(report);
    REQUIRE(report.value().execution_order ==
            std::vector<std::string>{"macro-geography", "climate-biomes", "natural-resources"});
    REQUIRE(
        context.output<resources::NaturalResourceWorld>(resources::resource_generation_output_key));
}
TEST_CASE("Daily resource time-skip catch-up is seasonally deterministic")
{
    generation::GenerationContext sequential_context{cfg(4243)};
    generation::GenerationContext skipped_context{cfg(4243)};
    auto sequential = make(sequential_context);
    auto skipped = make(skipped_context);
    const auto *fresh = resources::find_resource_type("WATER_FRESH");
    REQUIRE(fresh);
    auto stock = std::find_if(sequential.stocks.begin(), sequential.stocks.end(),
                              [&](const auto &entry) { return entry.type == fresh->id; });
    REQUIRE(stock != sequential.stocks.end());
    const auto sample = stock->sample_index;
    auto definition = standard_calendar();
    const auto ticks = definition.ticks_per_day();
    simulation::WorldCalendar calendar{definition, {}};
    const auto deltas_for = [&](std::uint64_t day, simulation::WorldSeason season)
    {
        static_cast<void>(day);
        std::uint32_t regen = 25U;
        switch (season)
        {
        case simulation::WorldSeason::spring:
            regen = 100U;
            break;
        case simulation::WorldSeason::summer:
            regen = 200U;
            break;
        case simulation::WorldSeason::autumn:
            regen = 75U;
            break;
        case simulation::WorldSeason::winter:
            break;
        }
        return std::vector<resources::ResourceDailyDelta>{{sample, fresh->id, regen, 20, 10}};
    };
    for (std::uint64_t day = 1; day <= 91; ++day)
    {
        const auto season = calendar.date_at((day - 1U) * ticks).season;
        REQUIRE(resources::apply_resource_daily_cycle(sequential, deltas_for(day, season), day));
    }
    simulation::SimulationPipeline pipeline;
    REQUIRE(resources::register_resource_daily_system(
        pipeline, skipped, calendar, ticks,
        [&](std::uint64_t day, simulation::WorldSeason season)
        {
            return core::Result<std::vector<resources::ResourceDailyDelta>>::success(
                deltas_for(day, season));
        }));
    const auto target = 91U * ticks;
    const auto result = pipeline.execute_tick({target - 1U, target, simulation::SimulationStep{1}});
    REQUIRE(result.succeeded());
    REQUIRE(sequential.last_processed_day == 91);
    REQUIRE(skipped.last_processed_day == 91);
    REQUIRE(sequential.stocks == skipped.stocks);
    REQUIRE(sequential.canonical_hash == skipped.canonical_hash);
    REQUIRE(sequential.snapshot_hash == skipped.snapshot_hash);
    REQUIRE(sequential.ledger_chain_hash == skipped.ledger_chain_hash);
}

TEST_CASE("GY-08 exposes plant biomass only as a read-only aggregate of authoritative GY-07 state")
{
    ecology::EcologyState state{};
    state.macro_columns = 2U;
    state.macro_rows = 1U;
    const ecology::HabitatSuitability habitat{ecology::SuitabilityClass::optimal, 800000U};
    state.plants = {{0U, ecology::PlantSpeciesId{1U}, 500000U, 250000U, 120U, 0U, 0U, 0U, habitat},
                    {0U, ecology::PlantSpeciesId{2U}, 400000U, 200000U, 80U, 0U, 0U, 0U, habitat},
                    {1U, ecology::PlantSpeciesId{1U}, 300000U, 150000U, 50U, 0U, 0U, 0U, habitat}};
    const auto original = state;

    const auto aggregate = resources::aggregate_ecological_plant_biomass(state);
    REQUIRE(aggregate);
    REQUIRE(aggregate.value().size() == 2U);
    REQUIRE(aggregate.value()[0].sample_index == 0U);
    REQUIRE(aggregate.value()[0].biomass_value == 200U);
    REQUIRE(aggregate.value()[1].sample_index == 1U);
    REQUIRE(aggregate.value()[1].biomass_value == 50U);
    REQUIRE(state == original);
}

TEST_CASE("GY-08 rejects malformed GY-07 state when deriving plant biomass")
{
    ecology::EcologyState state{};
    state.macro_columns = 1U;
    state.macro_rows = 1U;
    state.plants = {{1U, ecology::PlantSpeciesId{1U}, 500000U, 250000U, 10U, 0U, 0U, 0U,
                     ecology::HabitatSuitability{ecology::SuitabilityClass::optimal, 800000U}}};

    REQUIRE_FALSE(resources::aggregate_ecological_plant_biomass(state));
}

TEST_CASE("WorldSession save/load preserves natural resource continuation")
{
    generation::GenerationContext context{cfg(7308)};
    auto world = make(context);
    const auto *fresh = resources::find_resource_type("WATER_FRESH");
    REQUIRE(fresh);
    const auto stock = std::find_if(world.stocks.begin(), world.stocks.end(),
                                    [&](const auto &entry) { return entry.type == fresh->id; });
    REQUIRE(stock != world.stocks.end());
    REQUIRE(resources::apply_resource_daily_cycle(
        world, {{stock->sample_index, fresh->id, 125U, 25U, 10U}}, 1U));

    auto calendar = standard_calendar();
    auto definition = std::make_shared<const simulation::WorldDefinition>(calendar);
    simulation::persistence::SaveGame save;
    save.calendar_definition_id = calendar.id;
    save.calendar_definition_version = calendar.version;
    save.calendar_year = 2500U;
    save.month = 3U;
    save.day = 4U;

    simulation::persistence::SnapshotParticipantRegistry registry;
    resources::register_natural_resource_snapshot_factories(registry);
    const auto participants =
        resources::create_natural_resource_snapshot_participants(world, 8192U);
    save.participants = registry.capture(participants);

    const auto encoded = simulation::persistence::encode(save);
    const auto decoded = simulation::persistence::decode(encoded);
    auto session = simulation::persistence::WorldSession::restore(std::move(definition), decoded,
                                                                  {}, {}, nullptr, registry);

    const auto resumed_save = session->snapshot();
    const auto restored_participants = registry.restore(resumed_save.participants);
    const auto resumed_world = resources::assemble_natural_resource_snapshot(restored_participants);
    REQUIRE(resumed_world);
    REQUIRE(resumed_world.value().world_id == world.world_id);
    REQUIRE(resumed_world.value().canonical_hash == world.canonical_hash);
    REQUIRE(resumed_world.value().metadata_hash == world.metadata_hash);
    REQUIRE(resumed_world.value().snapshot_hash == world.snapshot_hash);
    REQUIRE(resumed_world.value().ledger_chain_hash == world.ledger_chain_hash);
    REQUIRE(resumed_world.value().last_processed_day == 1U);
    REQUIRE(resumed_world.value().stocks == world.stocks);
}

TEST_CASE(
    "Built-in natural cycles derive deterministic seasonal water changes and bind to the pipeline")
{
    // Seed 4242 is already covered by the core resource-generation fixture and
    // produces a valid macro geography with this exact configuration.
    generation::GenerationContext context{cfg(4242U)};
    const auto macro_config = mc();
    auto geography = generation::generate_macro_geography(context.configuration(), macro_config);
    if (!geography)
        FAIL(geography.error().message);
    REQUIRE(geography);
    REQUIRE(context.put_output("macro_geography", geography.value()));
    auto climate =
        generation::generate_climate_biomes(context, macro_config, generation::ClimateConfig{});
    REQUIRE(climate);
    auto world = resources::generate_natural_resources(context, geography.value(), climate.value());
    REQUIRE(world);

    const auto spring = resources::calculate_resource_daily_deltas(
        world.value(), geography.value(), climate.value(), simulation::WorldSeason::spring);
    const auto repeated = resources::calculate_resource_daily_deltas(
        world.value(), geography.value(), climate.value(), simulation::WorldSeason::spring);
    REQUIRE(spring);
    REQUIRE(repeated);
    REQUIRE(spring.value().size() == repeated.value().size());
    for (std::size_t i = 0; i < spring.value().size(); ++i)
    {
        REQUIRE(spring.value()[i].sample_index == repeated.value()[i].sample_index);
        REQUIRE(spring.value()[i].type == repeated.value()[i].type);
        REQUIRE(spring.value()[i].regeneration_units == repeated.value()[i].regeneration_units);
        REQUIRE(spring.value()[i].requested_extraction_units == 0U);
        REQUIRE(spring.value()[i].natural_loss_units == repeated.value()[i].natural_loss_units);
        const auto *definition = resources::find_resource_type(spring.value()[i].type);
        REQUIRE(definition);
        REQUIRE((definition->canonical_id == "WATER_FRESH" ||
                 definition->canonical_id == "WATER_SALT"));
        const auto stock =
            std::find_if(world.value().stocks.begin(), world.value().stocks.end(),
                         [&](const auto &entry)
                         {
                             return entry.sample_index == spring.value()[i].sample_index &&
                                    entry.type == spring.value()[i].type;
                         });
        REQUIRE(stock != world.value().stocks.end());
        if (definition->canonical_id == "WATER_SALT")
        {
            REQUIRE(spring.value()[i].natural_loss_units == 0U);
            REQUIRE(spring.value()[i].regeneration_units ==
                    stock->capacity_units * resources::resource_salt_water_regeneration_rate_ppm /
                        1000000U);
        }
        else
        {
            const auto &regional = climate.value().samples[stock->sample_index].seasons[0U];
            const auto precipitation_factor =
                resources::resource_fresh_water_regeneration_rate_ppm *
                regional.precipitation_milli / generation::maximum_precipitation_milli;
            const auto regeneration_rate =
                precipitation_factor * (1000000U - regional.aridity_ppm) / 1000000U;
            const auto loss_rate = resources::resource_fresh_water_natural_loss_rate_ppm *
                                   regional.aridity_ppm / 1000000U;
            REQUIRE(spring.value()[i].regeneration_units ==
                    stock->capacity_units * regeneration_rate / 1000000U);
            REQUIRE(spring.value()[i].natural_loss_units ==
                    stock->amount_units * loss_rate / 1000000U);
        }
    }

    auto mismatched_world = world.value();
    mismatched_world.climate_hash ^= 1U;
    REQUIRE_FALSE(resources::calculate_resource_daily_deltas(
        mismatched_world, geography.value(), climate.value(), simulation::WorldSeason::spring));

    const auto calendar_definition = standard_calendar();
    simulation::WorldCalendar calendar{calendar_definition, {}};
    simulation::SimulationPipeline pipeline;
    REQUIRE(resources::register_resource_daily_system(pipeline, world.value(), calendar,
                                                      calendar_definition.ticks_per_day(),
                                                      geography.value(), climate.value()));
    const auto ticks = calendar_definition.ticks_per_day();
    const auto first_day =
        pipeline.execute_tick({ticks - 1U, ticks, simulation::SimulationStep{1U}});
    REQUIRE(first_day.succeeded());
    REQUIRE(world.value().last_processed_day == 1U);
    REQUIRE(world.value().ledger_sequence == 1U);
    REQUIRE(world.value().validate());
}

TEST_CASE("Built-in natural cycles preserve sequential and time-skip resource state parity")
{
    generation::GenerationContext sequential_context{cfg(9308U)};
    generation::GenerationContext skipped_context{cfg(9308U)};
    const auto macro_config = mc();

    auto sequential_geography =
        generation::generate_macro_geography(sequential_context.configuration(), macro_config);
    auto skipped_geography =
        generation::generate_macro_geography(skipped_context.configuration(), macro_config);
    REQUIRE(sequential_geography);
    REQUIRE(skipped_geography);
    REQUIRE(sequential_context.put_output("macro_geography", sequential_geography.value()));
    REQUIRE(skipped_context.put_output("macro_geography", skipped_geography.value()));

    auto sequential_climate = generation::generate_climate_biomes(sequential_context, macro_config,
                                                                  generation::ClimateConfig{});
    auto skipped_climate = generation::generate_climate_biomes(skipped_context, macro_config,
                                                               generation::ClimateConfig{});
    REQUIRE(sequential_climate);
    REQUIRE(skipped_climate);

    auto sequential_world = resources::generate_natural_resources(
        sequential_context, sequential_geography.value(), sequential_climate.value());
    auto skipped_world = resources::generate_natural_resources(
        skipped_context, skipped_geography.value(), skipped_climate.value());
    REQUIRE(sequential_world);
    REQUIRE(skipped_world);

    const auto calendar_definition = standard_calendar();
    const auto ticks_per_day = calendar_definition.ticks_per_day();
    simulation::WorldCalendar calendar{calendar_definition, {}};
    constexpr std::uint64_t elapsed_days = 120U;

    for (std::uint64_t day = 1U; day <= elapsed_days; ++day)
    {
        const auto day_start = core::time::WorldTick{(day - 1U) * ticks_per_day};
        const auto season = calendar.date_at(day_start).season;
        const auto deltas = resources::calculate_resource_daily_deltas(
            sequential_world.value(), sequential_geography.value(), sequential_climate.value(),
            season);
        REQUIRE(deltas);
        REQUIRE(
            resources::apply_resource_daily_cycle(sequential_world.value(), deltas.value(), day));
    }

    simulation::SimulationPipeline pipeline;
    REQUIRE(resources::register_resource_daily_system(pipeline, skipped_world.value(), calendar,
                                                      ticks_per_day, skipped_geography.value(),
                                                      skipped_climate.value()));
    const auto target_tick = elapsed_days * ticks_per_day;
    const auto skipped_result =
        pipeline.execute_tick({target_tick - 1U, target_tick, simulation::SimulationStep{1U}});
    REQUIRE(skipped_result.succeeded());

    REQUIRE(sequential_world.value().last_processed_day == elapsed_days);
    REQUIRE(skipped_world.value().last_processed_day == elapsed_days);
    REQUIRE(sequential_world.value().ledger_sequence == skipped_world.value().ledger_sequence);
    REQUIRE(sequential_world.value().stocks == skipped_world.value().stocks);
    REQUIRE(sequential_world.value().canonical_hash == skipped_world.value().canonical_hash);
    REQUIRE(sequential_world.value().metadata_hash == skipped_world.value().metadata_hash);
    REQUIRE(sequential_world.value().ledger_chain_hash == skipped_world.value().ledger_chain_hash);
    REQUIRE(sequential_world.value().snapshot_hash == skipped_world.value().snapshot_hash);
}
