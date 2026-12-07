#include "eldoria/ecology/ecology_generation.hpp"
#include "eldoria/resources/natural_resources.hpp"
#include "eldoria/resources/natural_resources_persistence.hpp"
#include "eldoria/simulation/ecology_simulation.hpp"
#include "eldoria/simulation/persistence/ecology_snapshot_participant.hpp"
#include "eldoria/simulation/world_calendar.hpp"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>

#include <psapi.h>
#else
#include <sys/resource.h>
#endif
using namespace eldoria;
namespace persistence = simulation::persistence;
namespace resources = eldoria::resources;
namespace
{
std::uint64_t peak_memory_bytes() noexcept
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),
                             reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                             sizeof(counters)))
        return static_cast<std::uint64_t>(counters.PeakWorkingSetSize);
    return 0U;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0)
        return static_cast<std::uint64_t>(usage.ru_maxrss) * 1024U;
    return 0U;
#endif
}
struct Profile
{
    const char *name;
    std::uint32_t columns, rows;
};
struct Report
{
    std::ofstream output;
    explicit Report(const std::filesystem::path &path) : output(path)
    {
        if (!output)
            throw std::runtime_error("Cannot open ecology benchmark report");
        output << "profile,operation,milliseconds,peak_memory_bytes,artifact_bytes,habitat_"
                  "entries,plant_communities,animal_populations,resource_stocks\n";
    }
    void row(const char *profile, const char *operation, double ms, std::uint64_t bytes,
             const ecology::EcologyState *state = nullptr)
    {
        output << profile << ',' << operation << ',' << ms << ',' << peak_memory_bytes() << ','
               << bytes << ',' << (state ? state->plants.size() + state->populations.size() : 0U)
               << ',' << (state ? state->plants.size() : 0U) << ','
               << (state ? state->populations.size() : 0U) << ",0\n";
        output.flush();
    }
    void resource_row(
        const char *profile, const char *operation, double ms, std::uint64_t bytes,
        std::uint64_t stocks)
    {
        output << profile << ',' << operation << ',' << ms << ',' << peak_memory_bytes() << ','
               << bytes << ",0,0,0," << stocks << '\n';
        output.flush();
    }
};
template <class F> double measure(F &&f)
{
    const auto start = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
        .count();
}
generation::GenerationConfiguration make_generation(std::uint64_t seed, std::uint32_t columns,
                                                    std::uint32_t rows)
{
    return {generation::GenerationSeed{seed},
            {world::WorldId{7U},
             {{0, 0}, {static_cast<std::int32_t>(columns), static_cast<std::int32_t>(rows)}},
             {16U, 8U}},
            generation::current_configuration_schema_version,
            "eldoria.gy07.benchmark",
            {1U, 0U, 0U}};
}
generation::MacroGeographyConfiguration make_macro(std::uint32_t columns, std::uint32_t rows)
{
    generation::MacroGeographyConfiguration c{};
    c.columns = columns;
    c.rows = rows;
    c.target_land_fraction_ppm = 400000U;
    c.minimum_major_landmasses = 2U;
    c.maximum_major_landmasses = 32U;
    c.minimum_major_landmass_samples = 32U;
    c.minimum_island_samples = 4U;
    c.elevation_amplitude = 10000U;
    c.mountain_threshold_ppm = 700000U;
    c.memory_budget_bytes = 1024ULL * 1024ULL * 1024ULL;
    return c;
}
simulation::WorldCalendarDefinition standard_calendar()
{
    const auto root = std::filesystem::path{ELDORIA_SOURCE_DIR};
    const auto path = root / "content" / "calendars" / "eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input)
        throw std::runtime_error("Cannot open standard calendar for resource benchmark");
    return simulation::load_world_calendar_definition(input);
}
std::vector<resources::ResourceDailyDelta>
resource_deltas(const resources::NaturalResourceWorld &world, std::size_t limit,
                simulation::WorldSeason season)
{
    const auto count = std::min(limit, world.stocks.size());
    std::vector<resources::ResourceDailyDelta> deltas;
    deltas.reserve(count);
    const auto extraction = 1U + static_cast<std::uint64_t>(season);
    for (std::size_t i = 0; i < count; ++i)
        deltas.push_back({world.stocks[i].sample_index, world.stocks[i].type, 0U, extraction, 0U});
    return deltas;
}

bool run_profile(const Profile &profile, Report &report)
{
    const auto gen =
        make_generation(0xE1D0AULL + profile.columns + profile.rows, profile.columns, profile.rows);
    const auto mc = make_macro(profile.columns, profile.rows);
    auto macro_result = generation::generate_macro_geography(gen, mc);
    if (!macro_result)
    {
        std::cerr << profile.name << " macro: " << macro_result.error().message << '\n';
        return false;
    }
    generation::GenerationContext context{gen};
    auto put = context.put_output("macro_geography", std::move(macro_result).value());
    if (!put)
    {
        std::cerr << put.error().message << '\n';
        return false;
    }
    const auto macro_ref = context.output<generation::MacroGeography>("macro_geography");
    if (!macro_ref)
        return false;
    const auto &macro = macro_ref.value().get();
    generation::ClimateBiomes climate{};
    const auto climate_ms = measure(
        [&]
        {
            auto result =
                generation::generate_climate_biomes(context, mc, generation::ClimateConfig{});
            if (!result)
                throw std::runtime_error(result.error().message);
            climate = std::move(result).value();
        });
    report.row(profile.name, "climate_generation", climate_ms, 0U);
    ecology::SpeciesCatalog catalog{};
    const auto catalog_ms = measure(
        [&]
        {
            auto result = ecology::generate_species_catalog(gen.seed.value());
            if (!result)
                throw std::runtime_error(result.error().message);
            catalog = std::move(result).value();
        });
    report.row(profile.name, "species_catalog", catalog_ms, 0U);
    ecology::EcologyGenerationArtifact artifact{};
    const auto initial_ms = measure(
        [&]
        {
            auto result = ecology::generate_initial_ecology(macro, climate);
            if (!result)
                throw std::runtime_error(result.error().message);
            artifact = std::move(result).value();
        });
    report.row(profile.name, "initial_distribution", initial_ms, 0U, &artifact.state);
    resources::NaturalResourcesGenerationStage resource_stage;
    std::cerr << "[benchmark] " << profile.name
              << " starting natural_resource_generation samples="
              << (static_cast<std::uint64_t>(profile.columns) * profile.rows)
              << " active_resource_types=34\n";
    const auto resource_generation_ms = measure(
        [&]
        {
            auto result = resource_stage.execute(context);
            if (!result)
                throw std::runtime_error(result.error().message);
        });
    std::cerr << "[benchmark] " << profile.name
              << " completed natural_resource_generation elapsed_ms="
              << resource_generation_ms << '\n';
    auto resource_ref =
        context.output<resources::NaturalResourceWorld>(resources::resource_generation_output_key);
    if (!resource_ref)
        throw std::runtime_error(resource_ref.error().message);
    const auto &resource_world = resource_ref.value().get();
    report.resource_row(profile.name, "natural_resource_generation", resource_generation_ms, 0U,
                        resource_world.stocks.size());
    std::uint64_t canonical_bytes = 0U;
    const auto canonical_roundtrip_ms = measure(
        [&]
        {
            auto bytes = resource_world.canonical_bytes();
            if (!bytes)
                throw std::runtime_error(bytes.error().message);
            canonical_bytes = bytes.value().size();
            auto decoded = resources::NaturalResourceWorld::from_canonical_bytes(bytes.value());
            if (!decoded || decoded.value().snapshot_hash != resource_world.snapshot_hash ||
                decoded.value().stocks != resource_world.stocks)
                throw std::runtime_error("Resource canonical byte roundtrip mismatch");
        });
    report.resource_row(profile.name, "resource_canonical_roundtrip", canonical_roundtrip_ms,
                        canonical_bytes, resource_world.stocks.size());
    persistence::SnapshotParticipantRegistry resource_registry;
    resources::register_natural_resource_snapshot_factories(resource_registry);
    std::vector<std::unique_ptr<persistence::SnapshotParticipant>> resource_participants;
    std::vector<persistence::ParticipantState> resource_saved;
    std::uint64_t resource_save_bytes = 0U;
    const auto resource_save_ms = measure(
        [&]
        {
            resource_participants =
                resources::create_natural_resource_snapshot_participants(resource_world);
            resource_saved = resource_registry.capture(resource_participants);
            for (const auto &part : resource_saved)
                resource_save_bytes += part.payload.size();
            resource_participants.clear();
            resource_participants.shrink_to_fit();
        });
    report.resource_row(profile.name, "resource_snapshot_encode", resource_save_ms,
                        resource_save_bytes, resource_world.stocks.size());
    const auto resource_restore_ms = measure(
        [&]
        {
            auto restored = resource_registry.restore(resource_saved);
            resource_saved.clear();
            resource_saved.shrink_to_fit();
            auto assembled = resources::assemble_natural_resource_snapshot(restored);
            if (!assembled || assembled.value().snapshot_hash != resource_world.snapshot_hash ||
                assembled.value().stocks != resource_world.stocks)
                throw std::runtime_error("Resource participant snapshot roundtrip mismatch");
        });
    report.resource_row(profile.name, "resource_snapshot_restore", resource_restore_ms,
                        resource_save_bytes, resource_world.stocks.size());
    auto daily_resource_world = resource_world;
    auto daily_deltas = resource_deltas(resource_world, 100000U, simulation::WorldSeason::spring);
    const auto resource_daily_ms = measure(
        [&]
        {
            auto result =
                resources::apply_resource_daily_cycle(daily_resource_world, daily_deltas, 1U);
            if (!result)
                throw std::runtime_error(result.error().message);
        });
    report.resource_row(profile.name, "resource_daily_transition_up_to_100k", resource_daily_ms,
                        daily_deltas.size() * sizeof(resources::ResourceDailyDelta),
                        daily_resource_world.stocks.size());

    auto participants =
        persistence::create_ecology_snapshot_participants(artifact.species_catalog, artifact.state);
    persistence::SnapshotParticipantRegistry registry;
    persistence::register_ecology_snapshot_factories(registry);
    std::vector<persistence::ParticipantState> saved;
    const auto save_ms = measure([&] { saved = registry.capture(participants); });
    std::uint64_t save_bytes = 0U;
    for (const auto &p : saved)
        save_bytes += p.payload.size();
    report.row(profile.name, "snapshot_encode", save_ms, save_bytes, &artifact.state);
    const auto restore_ms = measure(
        [&]
        {
            auto restored = registry.restore(saved);
            auto snapshot = persistence::assemble_ecology_snapshot(restored);
            if (snapshot.state != artifact.state ||
                snapshot.species_catalog != artifact.species_catalog)
                throw std::runtime_error("Snapshot roundtrip mismatch");
        });
    report.row(profile.name, "snapshot_restore", restore_ms, save_bytes, &artifact.state);
    participants.clear();
    participants.shrink_to_fit();
    saved.clear();
    saved.shrink_to_fit();
    auto one_day = artifact.state;
    const auto daily_ms = measure(
        [&]
        {
            auto result =
                simulation::advance_ecology_day(one_day, artifact.species_catalog, macro, climate,
                                                1U, simulation::WorldSeason::spring);
            if (!result)
                throw std::runtime_error(result.error().message);
        });
    report.row(profile.name, "daily_update", daily_ms, save_bytes, &one_day);
    auto seasonal = one_day;
    const auto seasonal_ms = measure(
        [&]
        {
            auto result =
                simulation::advance_ecology_day(seasonal, artifact.species_catalog, macro, climate,
                                                2U, simulation::WorldSeason::summer);
            if (!result)
                throw std::runtime_error(result.error().message);
        });
    report.row(profile.name, "seasonal_reassessment", seasonal_ms, save_bytes, &seasonal);
    if (profile.columns == 128U && profile.rows == 64U)
    {
        auto normal = artifact.state;
        auto skipped = artifact.state;
        const auto normal_ms = measure(
            [&]
            {
                for (std::uint64_t day = 1U; day <= 360U; ++day)
                {
                    const auto season = static_cast<simulation::WorldSeason>((day - 1U) / 90U);
                    auto result = simulation::advance_ecology_day(normal, artifact.species_catalog,
                                                                  macro, climate, day, season);
                    if (!result)
                        throw std::runtime_error(result.error().message);
                }
            });
        const auto skip_ms = measure(
            [&]
            {
                for (std::uint64_t day = 1U; day <= 360U; ++day)
                {
                    const auto season = static_cast<simulation::WorldSeason>((day - 1U) / 90U);
                    auto result = simulation::advance_ecology_day(skipped, artifact.species_catalog,
                                                                  macro, climate, day, season);
                    if (!result)
                        throw std::runtime_error(result.error().message);
                }
            });
        if (normal != skipped)
            throw std::runtime_error("360-day canonical state mismatch");
        report.row(profile.name, "360_day_normal", normal_ms, save_bytes, &normal);
        report.row(profile.name, "360_day_time_skip", skip_ms, save_bytes, &skipped);
        auto resource_normal = resource_world;
        auto resource_skipped = resource_world;
        const auto calendar_definition = standard_calendar();
        const auto ticks_per_day = calendar_definition.ticks_per_day();
        simulation::WorldCalendar calendar{calendar_definition, {}};
        const auto resource_normal_ms = measure(
            [&]
            {
                for (std::uint64_t day = 1U; day <= 360U; ++day)
                {
                    const auto season = calendar.date_at((day - 1U) * ticks_per_day).season;
                    auto deltas = resource_deltas(resource_world, 1000U, season);
                    auto applied =
                        resources::apply_resource_daily_cycle(resource_normal, deltas, day);
                    if (!applied)
                        throw std::runtime_error(applied.error().message);
                }
            });
        simulation::SimulationPipeline resource_pipeline;
        auto registered = resources::register_resource_daily_system(
            resource_pipeline, resource_skipped, calendar, ticks_per_day,
            [&](std::uint64_t, simulation::WorldSeason season)
            {
                return core::Result<std::vector<resources::ResourceDailyDelta>>::success(
                    resource_deltas(resource_world, 1000U, season));
            });
        if (!registered)
            throw std::runtime_error(registered.error().message);
        const auto resource_skip_ms = measure(
            [&]
            {
                const auto target = 360U * ticks_per_day;
                auto result = resource_pipeline.execute_tick(
                    {target - 1U, target, simulation::SimulationStep{1U}});
                if (!result.succeeded())
                    throw std::runtime_error(result.message);
            });
        if (resource_normal.stocks != resource_skipped.stocks ||
            resource_normal.snapshot_hash != resource_skipped.snapshot_hash ||
            resource_normal.ledger_chain_hash != resource_skipped.ledger_chain_hash)
            throw std::runtime_error("GY-08 360-day sequential/time-skip state mismatch");
        report.resource_row(profile.name, "resource_360_day_sequential", resource_normal_ms,
                            1000U * sizeof(resources::ResourceDailyDelta),
                            resource_normal.stocks.size());
        report.resource_row(profile.name, "resource_360_day_time_skip",
                            resource_skip_ms, 1000U * sizeof(resources::ResourceDailyDelta),
                            resource_skipped.stocks.size());

    }
    return true;
}
} // namespace
int main(int argc, char **argv)
{
    try
    {
        const std::filesystem::path output = argc > 1 ? argv[1] : "ecology-benchmark.csv";
        const std::string selected_profile = argc > 2 ? argv[2] : "all";
        const std::vector<Profile> profiles{
            {"small", 128U, 64U}, {"medium", 512U, 256U}, {"large", 2048U, 1024U}};
        if (selected_profile != "all" && selected_profile != "small" &&
            selected_profile != "medium" && selected_profile != "large")
            throw std::invalid_argument("Profile must be small, medium, large or all");

        Report report(output);
        bool selected_any = false;
        for (const auto &profile : profiles)
        {
            if (selected_profile != "all" && selected_profile != profile.name)
                continue;
            selected_any = true;
            std::cerr << "[benchmark] starting profile=" << profile.name << " grid="
                      << profile.columns << "x" << profile.rows << '\n';
            if (!run_profile(profile, report))
                return 2;
            if (peak_memory_bytes() > 4ULL * 1024ULL * 1024ULL * 1024ULL)
                throw std::runtime_error(
                    "World simulation benchmark exceeded 4 GiB peak RSS budget");
            std::cerr << "[benchmark] completed profile=" << profile.name
                      << " peak_rss_bytes=" << peak_memory_bytes() << '\n';
        }
        if (!selected_any)
            throw std::runtime_error("No benchmark profile was selected");
        std::cout << "Ecology benchmark report: " << output << " peak RSS=" << peak_memory_bytes()
                  << " bytes\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Ecology benchmark failed: " << e.what() << '\n';
        return 1;
    }
}
