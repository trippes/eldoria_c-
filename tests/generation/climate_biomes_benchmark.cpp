#include "eldoria/generation/climate_biomes.hpp"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string_view>
#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace
{

struct Profile final
{
    std::string_view name;
    std::uint32_t columns;
    std::uint32_t rows;
};

[[nodiscard]] bool peak_memory_bytes(std::uint64_t &output) noexcept
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return false;
    output = static_cast<std::uint64_t>(counters.PeakWorkingSetSize);
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        return false;
#if defined(__APPLE__)
    output = static_cast<std::uint64_t>(usage.ru_maxrss);
#else
    output = static_cast<std::uint64_t>(usage.ru_maxrss) * 1024U;
#endif
#endif
    return true;
}

[[nodiscard]] const Profile *find_profile(std::string_view name) noexcept
{
    static constexpr Profile profiles[] = {
        {"small", 128U, 64U}, {"medium", 512U, 256U}, {"large", 2048U, 1024U}};
    for (const auto &profile : profiles)
    {
        if (profile.name == name)
            return &profile;
    }
    return nullptr;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::cerr << "Usage: eldoria_climate_biomes_benchmark <small|medium|large> <report-path>\n";
        return 2;
    }

    const auto *profile = find_profile(argv[1]);
    if (profile == nullptr)
    {
        std::cerr << "Unknown climate/biomes benchmark profile\n";
        return 2;
    }

    eldoria::generation::GenerationConfiguration generation{
        eldoria::generation::GenerationSeed{0x123456789ABCDEF0ULL},
        {eldoria::world::WorldId{1U},
         {{0, 0},
          {static_cast<std::int64_t>(profile->columns), static_cast<std::int64_t>(profile->rows)}},
         {1, 1}},
        eldoria::generation::current_configuration_schema_version,
        "eldoria.stage6.benchmark",
        {1, 0, 0}};

    eldoria::generation::MacroGeographyConfiguration geography_configuration{};
    geography_configuration.columns = profile->columns;
    geography_configuration.rows = profile->rows;
    geography_configuration.target_land_fraction_ppm = 400000U;
    geography_configuration.minimum_major_landmasses = 2U;
    geography_configuration.maximum_major_landmasses = 128U;
    geography_configuration.minimum_major_landmass_samples = 128U;
    geography_configuration.minimum_island_samples = 4U;
    geography_configuration.elevation_amplitude = 100000U;
    geography_configuration.mountain_threshold_ppm = 700000U;
    geography_configuration.memory_budget_bytes = 256U * 1024U * 1024U;

    const auto geography_started = std::chrono::steady_clock::now();
    auto geography =
        eldoria::generation::generate_macro_geography(generation, geography_configuration);
    const auto geography_finished = std::chrono::steady_clock::now();
    if (!geography)
    {
        std::cerr << "Macro geography prerequisite failed: " << geography.error().message << '\n';
        return 1;
    }

    const auto geography_sample_count = geography.value().samples.size();
    const auto geography_sample_bytes =
        geography_sample_count * sizeof(eldoria::generation::MacroGeographySample);
    eldoria::generation::GenerationContext context{generation};
    const auto input_inserted = context.put_output("macro_geography", std::move(geography.value()));
    if (!input_inserted)
    {
        std::cerr << "Unable to install typed MacroGeography input: "
                  << input_inserted.error().message << '\n';
        return 1;
    }

    const eldoria::generation::ClimateConfig climate_configuration{};
    const auto climate_started = std::chrono::steady_clock::now();
    const auto climate = eldoria::generation::generate_climate_biomes(
        context, geography_configuration, climate_configuration);
    const auto climate_finished = std::chrono::steady_clock::now();
    if (!climate)
    {
        std::cerr << "Climate/biomes benchmark failed: " << climate.error().message << '\n';
        return 1;
    }

    const auto calculated_hash = climate.value().calculate_content_hash();
    if (!calculated_hash || calculated_hash.value() != climate.value().content_hash ||
        climate.value().metadata_hash != climate.value().calculate_metadata_hash())
    {
        std::cerr << "Climate artifact hash verification failed\n";
        return 1;
    }

    std::uint64_t peak_bytes{0U};
    if (!peak_memory_bytes(peak_bytes))
    {
        std::cerr << "Peak process memory measurement is unavailable on this runner\n";
        return 1;
    }

    const auto geography_elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                          geography_finished - geography_started)
                                          .count();
    const auto climate_elapsed_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(climate_finished - climate_started)
            .count();
    const auto total_elapsed_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(climate_finished - geography_started)
            .count();
    const auto climate_sample_bytes =
        climate.value().samples.size() * sizeof(eldoria::generation::ClimateBiomesSample);
    const auto estimated_artifact_sample_bytes = geography_sample_bytes + climate_sample_bytes;

    std::ofstream report{argv[2], std::ios::out | std::ios::trunc};
    if (!report)
    {
        std::cerr << "Unable to create climate/biomes benchmark report\n";
        return 1;
    }

    report << "profile=" << profile->name << '\n'
           << "columns=" << profile->columns << '\n'
           << "rows=" << profile->rows << '\n'
           << "sample_count=" << climate.value().samples.size() << '\n'
           << "macro_geography_elapsed_ms=" << geography_elapsed_ms << '\n'
           << "climate_biomes_elapsed_ms=" << climate_elapsed_ms << '\n'
           << "total_pipeline_elapsed_ms=" << total_elapsed_ms << '\n'
           << "peak_process_memory_bytes=" << peak_bytes << '\n'
           << "macro_geography_sample_bytes=" << geography_sample_bytes << '\n'
           << "climate_biomes_sample_bytes=" << climate_sample_bytes << '\n'
           << "estimated_artifact_sample_bytes=" << estimated_artifact_sample_bytes << '\n'
           << "sizeof_macro_geography_sample=" << sizeof(eldoria::generation::MacroGeographySample)
           << '\n'
           << "sizeof_climate_biomes_sample=" << sizeof(eldoria::generation::ClimateBiomesSample)
           << '\n'
           << "content_hash=" << climate.value().content_hash << '\n'
           << "metadata_hash=" << climate.value().metadata_hash << '\n';
    report.close();
    if (!report)
    {
        std::cerr << "Failed while writing climate/biomes benchmark report\n";
        return 1;
    }

    std::cout << "CLIMATE_BIOMES_BENCHMARK_REPORT\n"
              << "profile=" << profile->name << '\n'
              << "sample_count=" << climate.value().samples.size() << '\n'
              << "macro_geography_elapsed_ms=" << geography_elapsed_ms << '\n'
              << "climate_biomes_elapsed_ms=" << climate_elapsed_ms << '\n'
              << "total_pipeline_elapsed_ms=" << total_elapsed_ms << '\n'
              << "peak_process_memory_bytes=" << peak_bytes << '\n'
              << "macro_geography_sample_bytes=" << geography_sample_bytes << '\n'
              << "climate_biomes_sample_bytes=" << climate_sample_bytes << '\n'
              << "estimated_artifact_sample_bytes=" << estimated_artifact_sample_bytes << '\n'
              << "content_hash=" << climate.value().content_hash << '\n'
              << "metadata_hash=" << climate.value().metadata_hash << '\n';
    std::cout << "Wrote " << profile->name << " climate/biomes benchmark report to " << argv[2]
              << '\n';
    return 0;
}
