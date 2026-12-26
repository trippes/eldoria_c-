#include "eldoria/ecology/ecology_generation.hpp"
#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/resources/gy09_global_daily_barrier.hpp"
#include "eldoria/resources/natural_resources_persistence.hpp"
#include "eldoria/simulation/gy09_world_context.hpp"
#include "eldoria/simulation/persistence/ecology_snapshot_participant.hpp"
#include "eldoria/simulation/persistence/gy09_world_session.hpp"
#include "eldoria/simulation/persistence/regional_lifecycle_participant.hpp"
#include "eldoria/simulation/regional_event_ledger.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <psapi.h>
#include <windows.h>
#else
#include <sys/resource.h>
#endif

using namespace eldoria;
namespace resources = eldoria::resources;
namespace simulation = eldoria::simulation;
namespace persistence = eldoria::simulation::persistence;
namespace world = eldoria::world;

namespace
{
struct Profile final
{
    const char *name;
    std::uint32_t columns;
    std::uint32_t rows;
    std::size_t regions;
    std::size_t events;
};

// RSS collection is fail-closed: unavailable or invalid OS measurements abort the benchmark.
std::uint64_t peak_rss_bytes()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
                              reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                              sizeof(counters)))
        throw std::system_error{static_cast<int>(GetLastError()), std::system_category(),
                                "GetProcessMemoryInfo failed"};
    if (counters.PeakWorkingSetSize == 0)
        throw std::runtime_error{"GetProcessMemoryInfo returned an invalid zero peak working set"};
    return static_cast<std::uint64_t>(counters.PeakWorkingSetSize);
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        throw std::system_error{errno, std::generic_category(), "getrusage(RUSAGE_SELF) failed"};
    if (usage.ru_maxrss <= 0)
        throw std::runtime_error{"getrusage returned an invalid zero or negative peak RSS"};

    const auto peak = static_cast<std::uint64_t>(usage.ru_maxrss);
#ifdef __APPLE__
    constexpr std::uint64_t rss_unit_bytes = 1U;
#else
    constexpr std::uint64_t rss_unit_bytes = 1024U;
#endif
    if (peak > UINT64_MAX / rss_unit_bytes)
        throw std::overflow_error{"Peak RSS byte conversion overflow"};
    return peak * rss_unit_bytes;
#endif
}

constexpr auto scenario_timeout = std::chrono::seconds{90};
constexpr auto profile_timeout = std::chrono::minutes{5};
constexpr std::uint64_t memory_limit_bytes = 4ULL * 1024ULL * 1024ULL * 1024ULL;

struct ExecutionBudget final
{
    std::chrono::steady_clock::time_point profile_deadline{std::chrono::steady_clock::now() +
                                                           profile_timeout};
    std::chrono::steady_clock::time_point scenario_deadline{};
    std::string profile_name;

    explicit ExecutionBudget(std::string name) : profile_name{std::move(name)} {}

    void begin_scenario(std::string_view scenario)
    {
        const auto now = std::chrono::steady_clock::now();
        if (now >= profile_deadline)
            throw std::runtime_error{"GY-09 profile time budget exhausted: " + profile_name};
        scenario_deadline = std::min(profile_deadline, now + scenario_timeout);
        std::cerr << "[GY-09 benchmark] " << profile_name << '/' << scenario
                  << " started (scenario limit 90s)\n";
    }

    void checkpoint() const
    {
        const auto now = std::chrono::steady_clock::now();
        if (now >= profile_deadline)
            throw std::runtime_error{"GY-09 profile time budget exhausted: " + profile_name};
        if (scenario_deadline != std::chrono::steady_clock::time_point{} &&
            now >= scenario_deadline)
            throw std::runtime_error{"GY-09 scenario time budget exhausted in profile: " +
                                     profile_name};
        const auto rss = peak_rss_bytes();
        if (rss > memory_limit_bytes)
            throw std::runtime_error{"GY-09 benchmark exceeded the 4 GiB peak RSS budget"};
    }
};

ExecutionBudget *active_budget = nullptr;

template <typename Callback> double measure(std::string_view scenario, Callback &&callback)
{
    if (active_budget == nullptr)
        throw std::logic_error{"GY-09 benchmark execution budget is not active"};
    active_budget->begin_scenario(scenario);
    const auto start = std::chrono::steady_clock::now();
    callback();
    active_budget->checkpoint();
    const auto elapsed =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::cerr << "[GY-09 benchmark] " << scenario << " completed in " << elapsed << " ms\n";
    return elapsed;
}

struct Report final
{
    std::ofstream output;
    explicit Report(const std::filesystem::path &path) : output{path}
    {
        if (!output)
            throw std::runtime_error{"Cannot open GY-09 benchmark report"};
        output << "profile,scenario,milliseconds,peak_rss_bytes,serialized_bytes,"
                  "region_count,event_count,catchup_days,ecology_hash,resource_hash\n";
    }
    void row(const Profile &profile, std::string_view scenario, double milliseconds,
             std::uint64_t bytes, std::size_t regions, std::size_t events, std::uint64_t days,
             std::uint64_t ecology_hash, std::uint64_t resource_hash)
    {
        const auto rss = peak_rss_bytes();
        output << profile.name << ',' << scenario << ',' << milliseconds << ',' << rss << ','
               << bytes << ',' << regions << ',' << events << ',' << days << ',' << ecology_hash
               << ',' << resource_hash << '\n';
        output.flush();
        if (!output)
            throw std::runtime_error{"Failed to write GY-09 benchmark report row"};
    }
};

generation::GenerationConfiguration generation_config(const Profile &profile)
{
    return {
        generation::GenerationSeed{0xE109ULL + profile.columns + profile.rows},
        {world::WorldId{7},
         {{0, 0},
          {static_cast<std::int32_t>(profile.columns), static_cast<std::int32_t>(profile.rows)}},
         {16, 8}},
        generation::current_configuration_schema_version,
        "eldoria.gy09.benchmark",
        {1, 0, 0}};
}

generation::MacroGeographyConfiguration macro_config(const Profile &profile)
{
    generation::MacroGeographyConfiguration config;
    config.columns = profile.columns;
    config.rows = profile.rows;
    config.target_land_fraction_ppm = 400000;
    config.minimum_major_landmasses = 2;
    config.maximum_major_landmasses = 32;
    config.minimum_major_landmass_samples = 32;
    config.minimum_island_samples = 4;
    config.elevation_amplitude = 10000;
    config.mountain_threshold_ppm = 700000;
    config.memory_budget_bytes = 1024ULL * 1024ULL * 1024ULL;
    return config;
}

simulation::WorldCalendarDefinition standard_calendar()
{
    const auto path = std::filesystem::path{ELDORIA_SOURCE_DIR} /
                      "content/calendars/eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input)
        throw std::runtime_error{"Cannot open standard calendar"};
    return simulation::load_world_calendar_definition(input);
}

void run_profile(const Profile &profile, Report &report)
{
    ExecutionBudget budget{profile.name};
    struct BudgetScope final
    {
        explicit BudgetScope(ExecutionBudget &value)
        {
            active_budget = &value;
        }
        ~BudgetScope()
        {
            active_budget = nullptr;
        }
    } budget_scope{budget};
    budget.checkpoint();

    const auto gen = generation_config(profile);
    const auto mc = macro_config(profile);
    auto generation_context = std::make_shared<generation::GenerationContext>(gen);

    const auto geography_ms =
        measure("macro_geography_generation",
                [&]
                {
                    auto result = generation::generate_macro_geography(gen, mc);
                    if (!result)
                        throw std::runtime_error(result.error().message);
                    auto stored = generation_context->put_output("macro_geography",
                                                                  std::move(result.value()));
                    if (!stored)
                        throw std::runtime_error(stored.error().message);
                });
    auto geography_ref = generation_context->output<generation::MacroGeography>("macro_geography");
    if (!geography_ref)
        throw std::runtime_error(geography_ref.error().message);
    const auto &geography = geography_ref.value().get();
    std::shared_ptr<const generation::MacroGeography> geography_ptr{generation_context, &geography};
    report.row(profile, "macro_geography_generation", geography_ms, 0, profile.regions,
               profile.events, 0, 0, 0);

    std::shared_ptr<const generation::ClimateBiomes> climate_ptr;
    const auto climate_ms = measure("climate_biomes_generation",
                                    [&]
                                    {
                                        auto result = generation::generate_climate_biomes(
                                            *generation_context, mc, generation::ClimateConfig{});
                                        if (!result)
                                            throw std::runtime_error(result.error().message);
                                        climate_ptr = std::make_shared<const generation::ClimateBiomes>(
                                            std::move(result.value()));
                                    });
    const auto &climate = *climate_ptr;
    report.row(profile, "climate_biomes_generation", climate_ms, 0, profile.regions, profile.events,
               0, 0, 0);

    auto initial_ecology = ecology::generate_initial_ecology(geography, climate);
    if (!initial_ecology)
        throw std::runtime_error(initial_ecology.error().message);
    auto catalog = initial_ecology.value().species_catalog;
    auto ecology_state = initial_ecology.value().state;

    resources::NaturalResourcesGenerationStage resource_stage;
    const auto resource_generation_ms =
        measure("natural_resource_generation",
                [&]
                {
                    auto result = resource_stage.execute(*generation_context);
                    if (!result)
                        throw std::runtime_error(result.error().message);
                });
    auto resource_ref =
        generation_context->output<resources::NaturalResourceWorld>(resources::resource_generation_output_key);
    if (!resource_ref)
        throw std::runtime_error(resource_ref.error().message);
    const auto initial_resources = resource_ref.value().get();
    report.row(profile, "natural_resource_generation", resource_generation_ms, 0, profile.regions,
               profile.events, 0, ecology::ecology_state_hash(ecology_state),
               initial_resources.canonical_hash);

    auto calendar_definition =
        std::make_shared<const simulation::WorldDefinition>(standard_calendar());
    const auto ticks_per_day = calendar_definition->calendar_definition().ticks_per_day();
    simulation::WorldCalendar calendar{calendar_definition->calendar_definition(), {}};

    auto geography_world = std::make_shared<const world::WorldDefinition>(gen.world_definition);
    const auto world_bounds = geography_world->bounds;
    const world::ContinentRecord continent{{1}, geography_world->id, world_bounds};
    const world::GeographicRegionRecord region{{1}, continent.id, world_bounds};
    std::size_t local_area_side = 1U;
    while (local_area_side * local_area_side < profile.regions)
        ++local_area_side;
    if (local_area_side * local_area_side != profile.regions ||
        profile.columns % local_area_side != 0U || profile.rows % local_area_side != 0U)
        throw std::runtime_error("GY-09 benchmark region profile cannot form a regular LocalArea grid");
    const auto local_area_width = profile.columns / static_cast<std::uint32_t>(local_area_side);
    const auto local_area_height = profile.rows / static_cast<std::uint32_t>(local_area_side);
    std::vector<simulation::LocalAreaWorldLink> local_area_links;
    local_area_links.reserve(profile.regions);
    for (std::size_t y = 0; y < local_area_side; ++y)
    {
        for (std::size_t x = 0; x < local_area_side; ++x)
        {
            const auto id = y * local_area_side + x + 1U;
            const world::LocalAreaRecord local_area{
                {id}, region.id,
                {{static_cast<std::int32_t>(x * local_area_width),
                  static_cast<std::int32_t>(y * local_area_height)},
                 {static_cast<std::int32_t>((x + 1U) * local_area_width),
                  static_cast<std::int32_t>((y + 1U) * local_area_height)}}};
            local_area_links.push_back({geography_world->id, continent, region, local_area});
        }
    }
    auto association = simulation::build_local_area_macro_association(
        *geography_world, geography, std::move(local_area_links));
    if (!association)
        throw std::runtime_error(association.error().message);

    simulation::Gy09WorldContextInput context_input;
    context_input.geography_world = std::move(geography_world);
    context_input.simulation_world = calendar_definition;
    context_input.macro_geography = std::move(geography_ptr);
    context_input.climate_biomes = std::move(climate_ptr);
    context_input.species_catalog =
        std::make_shared<const ecology::SpeciesCatalog>(catalog);
    context_input.resource_catalog_hash = resources::resource_catalog_canonical_hash();
    context_input.association =
        std::make_shared<const simulation::LocalAreaMacroAssociation>(std::move(association.value()));
    auto gy09_context_result = simulation::Gy09WorldContext::create(std::move(context_input));
    if (!gy09_context_result)
        throw std::runtime_error(gy09_context_result.error().message);
    const auto gy09_context = gy09_context_result.value();

    for (const std::uint64_t days : {1ULL, 30ULL, 360ULL})
    {
        auto sequential_ecology = ecology_state;
        auto sequential_resources = initial_resources;
        const auto sequential_ms =
            measure("global_barrier_sequential",
                    [&]
                    {
                        for (std::uint64_t day = 1; day <= days; ++day)
                        {
                            active_budget->checkpoint();
                            const auto target_tick = day * ticks_per_day;
                            auto result = resources::advance_gy09_global_daily_barrier(
                                sequential_ecology, sequential_resources, catalog, geography,
                                climate, calendar, ticks_per_day, target_tick);
                            if (!result)
                                throw std::runtime_error(result.error().message);
                        }
                    });
        report.row(profile, "global_barrier_sequential", sequential_ms, 0, profile.regions,
                   profile.events, days, ecology::ecology_state_hash(sequential_ecology),
                   sequential_resources.canonical_hash);

        auto catchup_ecology = ecology_state;
        auto catchup_resources = initial_resources;
        simulation::SimulationPipeline pipeline;
        auto registered = resources::register_gy09_global_daily_barrier(
            pipeline, catchup_ecology, catchup_resources, catalog, geography, climate, calendar,
            ticks_per_day);
        if (!registered)
            throw std::runtime_error(registered.error().message);
        const auto catchup_ms =
            measure("global_barrier_catchup",
                    [&]
                    {
                        const auto target_tick = days * ticks_per_day;
                        const auto result = pipeline.execute_tick(
                            {target_tick - 1U, target_tick, simulation::SimulationStep{1U}});
                        if (!result.succeeded())
                            throw std::runtime_error(result.message);
                    });
        if (sequential_ecology != catchup_ecology ||
            sequential_resources.stocks != catchup_resources.stocks ||
            sequential_resources.canonical_hash != catchup_resources.canonical_hash ||
            sequential_resources.ledger_chain_hash != catchup_resources.ledger_chain_hash)
            throw std::runtime_error("GY-07/GY-08 global barrier catch-up parity mismatch");
        report.row(profile, "global_barrier_catchup", catchup_ms, 0, profile.regions,
                   profile.events, days, ecology::ecology_state_hash(catchup_ecology),
                   catchup_resources.canonical_hash);
    }

    std::vector<simulation::RegionalLifecycleRecord> records;
    records.reserve(profile.regions);
    for (std::size_t i = 0; i < profile.regions; ++i)
    {
        simulation::RegionalLifecycleRecord record;
        record.world = world::WorldId{7};
        record.local_area = world::LocalAreaId{i + 1U};
        records.push_back(record);
    }
    auto manager_result =
        simulation::RegionalLifecycleManager::create(world::WorldId{7}, std::move(records));
    if (!manager_result)
        throw std::runtime_error(manager_result.error().message);
    auto high_lod = std::move(manager_result.value());
    const auto high_lod_ms =
        measure("all_lod_h_lifecycle", [&] { static_cast<void>(high_lod.canonical_hash()); });
    report.row(profile, "all_lod_h_lifecycle", high_lod_ms, 0, profile.regions, profile.events, 0,
               0, 0);

    auto mixed_lod = high_lod;
    const auto mixed_lod_ms = measure("mixed_lod_lifecycle",
                                      [&]
                                      {
                                          for (std::size_t i = 0; i < profile.regions; i += 2U)
                                          {
                                              active_budget->checkpoint();
                                              auto result = mixed_lod.transition_to_remote(
                                                  world::LocalAreaId{i + 1U}, 0, 0, false);
                                              if (!result)
                                                  throw std::runtime_error(result.error().message);
                                          }
                                          static_cast<void>(mixed_lod.canonical_hash());
                                      });
    report.row(profile, "mixed_lod_lifecycle", mixed_lod_ms, 0, profile.regions, profile.events, 0,
               0, 0);

    auto lifecycle_roundtrip_bytes = std::uint64_t{0};
    const auto lifecycle_snapshot_ms = measure(
        "lifecycle_save_load",
        [&]
        {
            simulation::persistence::RegionalLifecycleSnapshotParticipant participant{mixed_lod};
            const auto payload = participant.capture_state();
            lifecycle_roundtrip_bytes = payload.size();
            auto restored =
                simulation::persistence::RegionalLifecycleSnapshotParticipant::deserialize(payload);
            if (restored.canonical_hash() != mixed_lod.canonical_hash())
                throw std::runtime_error("Regional lifecycle snapshot parity mismatch");
        });
    report.row(profile, "lifecycle_save_load", lifecycle_snapshot_ms, lifecycle_roundtrip_bytes,
               profile.regions, profile.events, 0, 0, 0);

    auto activation = simulation::RegionalLifecycleManager::create(world::WorldId{7},
                                                                   {mixed_lod.records().front()});
    if (!activation)
        throw std::runtime_error(activation.error().message);
    auto reactivation_ms = measure(
        "deactivation_reactivation_long_catchup",
        [&]
        {
            const auto *record = activation.value().find(world::LocalAreaId{1});
            if (record == nullptr)
                throw std::runtime_error("Missing activation benchmark region");
            if (record->state == simulation::RegionalLifecycleState::active)
            {
                auto remote =
                    activation.value().transition_to_remote(world::LocalAreaId{1}, 0, 0, false);
                if (!remote)
                    throw std::runtime_error(remote.error().message);
            }
            auto begun = activation.value().begin_catch_up(world::LocalAreaId{1}, 360);
            if (!begun)
                throw std::runtime_error(begun.error().message);
            auto first = activation.value().commit_catch_up_batch(world::LocalAreaId{1}, 1, 120, 1);
            if (!first)
                throw std::runtime_error(first.error().message);
            auto second =
                activation.value().commit_catch_up_batch(world::LocalAreaId{1}, 121, 240, 2);
            if (!second)
                throw std::runtime_error(second.error().message);
            auto third =
                activation.value().commit_catch_up_batch(world::LocalAreaId{1}, 241, 360, 3);
            if (!third)
                throw std::runtime_error(third.error().message);
        });
    report.row(profile, "deactivation_reactivation_long_catchup", reactivation_ms, 0, 1,
               profile.events, 360, 0, 0);

    auto ledger = std::make_shared<simulation::RegionalEventLedger>(world::WorldId{7}, profile.events);
    const auto enqueue_ms =
        measure("event_enqueue_density",
                [&]
                {
                    for (std::size_t i = 0; i < profile.events; ++i)
                    {
                        if ((i & 63U) == 0U)
                            active_budget->checkpoint();
                        simulation::RegionalEventMetadata event;
                        event.id = simulation::EventId{i + 1U};
                        event.world = world::WorldId{7};
                        event.local_area = world::LocalAreaId{1};
                        event.world_tick = i % 360U;
                        event.calendar_day = i / 10U;
                        event.has_calendar_day = true;
                        event.event_type = "gy09.benchmark.event";
                        event.producer_system_id = "eldoria.ecology";
                        event.consumer_system_id = "eldoria.notifications";
                        event.importance = i % 16U == 0U
                                               ? simulation::RegionalEventImportance::critical
                                               : simulation::RegionalEventImportance::important;
                        event.deterministic_sequence = i;
                        event.payload.assign(32U, std::byte{0x2A});
                        auto result = ledger->enqueue(std::move(event));
                        if (!result)
                            throw std::runtime_error(result.error().message);
                    }
                });
    report.row(profile, "event_enqueue_density", enqueue_ms, 0, profile.regions, profile.events, 0,
               0, 0);

    std::uint64_t event_snapshot_bytes = 0;
    const auto event_save_load_ms =
        measure("event_queue_save_load",
                [&]
                {
                    auto pending = ledger->pending_events();
                    if (pending.size() != profile.events)
                        throw std::runtime_error("Event queue lost a pending event");
                    if (!pending.empty())
                    {
                        auto receipt = ledger->record_receipt(
                            {pending.front().id, pending.front().consumer_system_id,
                             pending.front().world_tick + 1U, 0xE109ULL});
                        if (!receipt)
                            throw std::runtime_error(receipt.error().message);
                    }
                    const auto bytes = ledger->serialize();
                    event_snapshot_bytes = bytes.size();
                    auto restored = simulation::RegionalEventLedger::deserialize(bytes);
                    if (restored.canonical_hash() != ledger->canonical_hash())
                        throw std::runtime_error("Durable event receipt snapshot parity mismatch");
                });
    report.row(profile, "event_queue_save_load", event_save_load_ms, event_snapshot_bytes,
               profile.regions, profile.events, 0, 0, 0);

    std::uint64_t combined_save_bytes = 0;
    const auto combined_save_load_ms =
        measure("combined_world_session_save_load",
                [&]
                {
                    persistence::SaveGame initial_save;
                    const auto &calendar = calendar_definition->calendar_definition();
                    initial_save.calendar_definition_id = calendar.id;
                    initial_save.calendar_definition_version = calendar.version;
                    initial_save.world_tick = 0;
                    initial_save.calendar_year = 2500;
                    initial_save.month = 3;
                    initial_save.day = 4;

                    auto session = persistence::WorldSession::restore(
                        calendar_definition, initial_save, {}, {});

                    auto add_participant = [&](std::unique_ptr<persistence::SnapshotParticipant> p)
                    {
                        auto added = session->register_snapshot_participant(std::move(p));
                        if (!added)
                            throw std::runtime_error(added.error().message);
                    };

                    add_participant(std::make_unique<persistence::RegionalLifecycleSnapshotParticipant>(
                        mixed_lod));
                    add_participant(
                        std::make_unique<simulation::RegionalEventLedgerParticipant>(ledger));

                    auto ecology_participants =
                        persistence::create_ecology_snapshot_participants(catalog, ecology_state);
                    for (auto &participant : ecology_participants)
                        add_participant(std::move(participant));

                    auto resource_participants =
                        resources::create_natural_resource_snapshot_participants(initial_resources);
                    for (auto &participant : resource_participants)
                        add_participant(std::move(participant));

                    persistence::SnapshotParticipantRegistry base_registry;
                    persistence::register_ecology_snapshot_factories(base_registry);
                    resources::register_natural_resource_snapshot_factories(base_registry);
                    const auto validation_registry =
                        persistence::Gy09WorldSession::participant_registry(gy09_context, base_registry);

                    persistence::Gy09WorldSessionSlot slot;
                    auto composed = slot.set(std::move(session), gy09_context);
                    if (!composed)
                        throw std::runtime_error(composed.error().message);
                    const auto before = slot.get()->snapshot();

                    const auto save_path = std::filesystem::temp_directory_path() /
                                            (std::string{"eldoria-gy09-combined-"} + profile.name +
                                             ".save");
                    std::error_code file_error;
                    std::filesystem::remove(save_path, file_error);
                    slot.save(save_path);
                    combined_save_bytes = std::filesystem::file_size(save_path);

                    slot.load(save_path, gy09_context, {}, {}, nullptr, base_registry);
                    const auto after = slot.get()->snapshot();
                    if (after.world_tick != before.world_tick ||
                        after.participants.size() != before.participants.size())
                        throw std::runtime_error("Combined WorldSession snapshot identity/count mismatch");

                    const auto restored_participants = validation_registry.restore(after.participants);
                    const auto restored_ecology =
                        persistence::assemble_ecology_snapshot(restored_participants);
                    if (ecology::ecology_state_hash(restored_ecology.state) !=
                            ecology::ecology_state_hash(ecology_state) ||
                        ecology::species_catalog_hash(restored_ecology.species_catalog) !=
                            ecology::species_catalog_hash(catalog))
                        throw std::runtime_error("Combined SaveGame ecology restore parity mismatch");

                    auto restored_resources =
                        resources::assemble_natural_resource_snapshot(restored_participants);
                    if (!restored_resources ||
                        restored_resources.value().canonical_hash != initial_resources.canonical_hash)
                        throw std::runtime_error("Combined SaveGame resource restore parity mismatch");

                    const persistence::RegionalLifecycleSnapshotParticipant *restored_lifecycle = nullptr;
                    const simulation::RegionalEventLedgerParticipant *restored_ledger = nullptr;
                    for (const auto &participant : restored_participants.active)
                    {
                        if (const auto *lifecycle =
                                dynamic_cast<const persistence::RegionalLifecycleSnapshotParticipant *>(
                                    participant.get()))
                            restored_lifecycle = lifecycle;
                        if (const auto *events =
                                dynamic_cast<const simulation::RegionalEventLedgerParticipant *>(
                                    participant.get()))
                            restored_ledger = events;
                    }
                    if (restored_lifecycle == nullptr || restored_ledger == nullptr ||
                        restored_lifecycle->manager().canonical_hash() != mixed_lod.canonical_hash() ||
                        restored_ledger->ledger()->canonical_hash() != ledger->canonical_hash())
                        throw std::runtime_error("Combined SaveGame GY-09 lifecycle/event restore parity mismatch");

                    std::filesystem::remove(save_path, file_error);
                });
    report.row(profile, "combined_world_session_save_load", combined_save_load_ms,
               combined_save_bytes, profile.regions, profile.events, 0,
               ecology::ecology_state_hash(ecology_state), initial_resources.canonical_hash);

    if (peak_rss_bytes() > memory_limit_bytes)
        throw std::runtime_error("GY-09 combined benchmark exceeded the 4 GiB peak RSS budget");
    std::cerr << "[GY-09 benchmark] completed " << profile.name
              << " peak_rss_bytes=" << peak_rss_bytes() << '\n';
}
} // namespace

int main(int argc, char **argv)
{
    try
    {
        const auto output = argc > 1 ? std::filesystem::path{argv[1]}
                                     : std::filesystem::path{"gy09-hybrid-benchmark.csv"};
        const std::string selected = argc > 2 ? argv[2] : "small";
        const std::vector<Profile> profiles{{"small", 128, 64, 16, 128},
                                            {"medium", 512, 256, 256, 4096},
                                            {"large", 2048, 1024, 4096, 16384}};
        if (selected != "all" && selected != "small" && selected != "medium" && selected != "large")
            throw std::invalid_argument("Profile must be small, medium, large or all");
        Report report{output};
        bool selected_any = false;
        for (const auto &profile : profiles)
        {
            if (selected != "all" && selected != profile.name)
                continue;
            selected_any = true;
            std::cerr << "[GY-09 benchmark] starting " << profile.name << " " << profile.columns
                      << "x" << profile.rows << '\n';
            run_profile(profile, report);
        }
        if (!selected_any)
            throw std::runtime_error("No benchmark profile selected");
        std::cout << "GY-09 benchmark report: " << output << " peak RSS=" << peak_rss_bytes()
                  << " bytes\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << "GY-09 benchmark failed: " << error.what() << '\n';
        return 1;
    }
}
