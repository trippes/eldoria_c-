#include "eldoria/generation/macro_geography.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <string_view>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace {

struct Profile final {
    std::string_view name;
    std::uint32_t columns;
    std::uint32_t rows;
    std::uint64_t expected_content_hash;
    std::uint64_t expected_metadata_hash;
};

[[nodiscard]] bool peak_memory_bytes(std::uint64_t& output) noexcept {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return false;
    output = static_cast<std::uint64_t>(counters.PeakWorkingSetSize);
    return true;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) return false;
#if defined(__APPLE__)
    output = static_cast<std::uint64_t>(usage.ru_maxrss);
#else
    output = static_cast<std::uint64_t>(usage.ru_maxrss) * 1024U;
#endif
    return true;
#endif
}

[[nodiscard]] const Profile* find_profile(std::string_view name) noexcept {
    static constexpr Profile profiles[] = {
        {"small", 128U, 64U, 8012015083033248816ULL, 1008415760837724474ULL},
        {"medium", 512U, 256U, 15277443469925490286ULL, 2224479128646402ULL},
        {"large", 2048U, 1024U, 3039205577542590012ULL, 719834451366165133ULL}
    };
    for (const auto& profile : profiles)
        if (profile.name == name) return &profile;
    return nullptr;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: eldoria_macro_geography_benchmark <small|medium|large> <report-path>\n";
        return 2;
    }
    const auto* profile = find_profile(argv[1]);
    if (profile == nullptr) {
        std::cerr << "Unknown macro geography benchmark profile\n";
        return 2;
    }

    eldoria::generation::GenerationConfiguration generation{
        eldoria::generation::GenerationSeed{0x123456789ABCDEF0ULL},
        {eldoria::world::WorldId{1U},
         {{0, 0}, {static_cast<std::int64_t>(profile->columns),
                   static_cast<std::int64_t>(profile->rows)}},
         {1, 1}},
        eldoria::generation::current_configuration_schema_version,
        "eldoria.stage5.benchmark", {1, 0, 0}
    };
    eldoria::generation::MacroGeographyConfiguration configuration{};
    configuration.columns = profile->columns;
    configuration.rows = profile->rows;
    configuration.target_land_fraction_ppm = 400000U;
    configuration.minimum_major_landmasses = 2U;
    configuration.maximum_major_landmasses = 128U;
    configuration.minimum_major_landmass_samples = std::max<std::uint64_t>(
        128U, static_cast<std::uint64_t>(profile->columns) * profile->rows / 1000U);
    configuration.minimum_island_samples = 4U;
    configuration.elevation_amplitude = 100000U;
    configuration.mountain_threshold_ppm = 700000U;
    configuration.memory_budget_bytes = 256U * 1024U * 1024U;

    const auto started = std::chrono::steady_clock::now();
    const auto result = eldoria::generation::generate_macro_geography(generation, configuration);
    const auto finished = std::chrono::steady_clock::now();
    if (!result) {
        std::cerr << "Macro geography benchmark failed: " << result.error().message << '\n';
        return 1;
    }

    const auto content_hash = result.value().content_hash();
    const auto metadata_hash = result.value().metadata_hash(generation, configuration);
    if (content_hash != profile->expected_content_hash
        || metadata_hash != profile->expected_metadata_hash) {
        std::cerr << "Macro geography benchmark hashes differ from the cross-platform golden profile\\n";
        return 1;
    }

    std::uint64_t peak_bytes{0U};
    const bool peak_available = peak_memory_bytes(peak_bytes);
    constexpr std::uint64_t canonical_header_bytes = 66U;
    constexpr std::uint64_t canonical_continent_bytes = 48U;
    constexpr std::uint64_t canonical_sample_bytes = 36U;
    const auto canonical_bytes = canonical_header_bytes
        + static_cast<std::uint64_t>(result.value().continents.size()) * canonical_continent_bytes
        + static_cast<std::uint64_t>(result.value().samples.size()) * canonical_sample_bytes;
    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        finished - started).count();
    if (!peak_available) {
        std::cerr << "Peak process memory measurement is unavailable on this runner\n";
        return 1;
    }
    if (peak_bytes > configuration.memory_budget_bytes) {
        std::cerr << "Peak process memory exceeded the 256 MiB benchmark ceiling\n";
        return 1;
    }

    std::ofstream report{argv[2], std::ios::out | std::ios::trunc};
    if (!report) {
        std::cerr << "Unable to create macro geography benchmark report\n";
        return 1;
    }
    report << "profile=" << profile->name << '\n'
           << "columns=" << profile->columns << '\n'
           << "rows=" << profile->rows << '\n'
           << "sample_count=" << result.value().samples.size() << '\n'
           << "elapsed_ms=" << elapsed_ms << '\n'
           << "peak_process_memory_bytes=" << peak_bytes << '\n'
           << "memory_budget_bytes=" << configuration.memory_budget_bytes << '\n'
           << "memory_budget_passed=true" << '\n'
           << "continent_summary_count=" << result.value().continents.size() << '\n'
           << "canonical_artifact_bytes=" << canonical_bytes << '\n'
           << "in_memory_sample_bytes="
           << result.value().samples.size() * sizeof(eldoria::generation::MacroGeographySample) << '\n'
           << "in_memory_continent_summary_bytes="
           << result.value().continents.size() * sizeof(eldoria::generation::MacroContinentSummary) << '\n'
           << "content_hash=" << content_hash << '\n'
           << "metadata_hash=" << metadata_hash << '\n';
    report.close();
    if (!report) {
        std::cerr << "Failed while writing macro geography benchmark report\n";
        return 1;
    }
    std::cout << "Wrote " << profile->name << " benchmark report to " << argv[2] << '\n';
    return 0;
}
