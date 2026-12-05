#include "eldoria/ecology/ecology_generation.hpp"
#include "eldoria/simulation/ecology_simulation.hpp"
#include "eldoria/simulation/persistence/ecology_snapshot_participant.hpp"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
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
                  "entries,plant_communities,animal_populations\n";
    }
    void row(const char *profile, const char *operation, double ms, std::uint64_t bytes,
             const ecology::EcologyState *state = nullptr)
    {
        output << profile << ',' << operation << ',' << ms << ',' << peak_memory_bytes() << ','
               << bytes << ',' << (state ? state->plants.size() + state->populations.size() : 0U)
               << ',' << (state ? state->plants.size() : 0U) << ','
               << (state ? state->populations.size() : 0U) << '\n';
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
    }
    return true;
}
} // namespace
int main(int argc, char **argv)
{
    try
    {
        const std::filesystem::path output = argc > 1 ? argv[1] : "ecology-benchmark.csv";
        Report report(output);
        const std::vector<Profile> profiles{
            {"small", 128U, 64U}, {"medium", 512U, 256U}, {"large", 2048U, 1024U}};
        for (const auto &profile : profiles)
            if (!run_profile(profile, report))
                return 2;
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
