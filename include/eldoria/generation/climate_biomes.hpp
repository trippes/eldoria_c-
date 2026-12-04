#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/core/numeric/checked_arithmetic.hpp"
#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/generation/generation_seed.hpp"
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/world/geography_records.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <span>
#include <vector>
namespace eldoria::generation {
inline constexpr std::uint16_t climate_biomes_format_version = 1U;
inline constexpr std::uint32_t climate_biomes_schema_version = 1U;
struct ClimateBiomesSample final {
    bool is_land{false};
    SeasonalClimateFields seasons{};
    Biome biome{Biome::none};
    [[nodiscard]] friend constexpr bool operator==(const ClimateBiomesSample&, const ClimateBiomesSample&) noexcept = default;
};
struct ClimateBiomes final {
    world::WorldId world_id{};
    world::WorldBounds world_bounds{};
    std::uint32_t columns{0U};
    std::uint32_t rows{0U};
    std::uint16_t format_version{climate_biomes_format_version};
    std::uint32_t schema_version{climate_biomes_schema_version};
    std::uint32_t climate_configuration_schema_version{::eldoria::generation::climate_configuration_schema_version};
    std::uint32_t climate_algorithm_version{climate_generator_algorithm_version};
    std::uint32_t generation_configuration_schema_version{current_configuration_schema_version};
    std::string generator_id{"eldoria.climate-biomes"};
    GenerationVersion generator_version{};
    std::string seed_derivation_version{GenerationSeed::derivation_version};
    std::uint32_t macro_geography_schema_version{0U};
    std::uint32_t macro_geography_configuration_schema_version{0U};
    std::uint64_t seed{0U};
    std::uint64_t macro_geography_content_hash{0U};
    std::uint64_t macro_geography_metadata_hash{0U};
    std::uint64_t climate_configuration_hash{0U};
    // Populated by the canonical serialization/hash stage (Gate 5).
    std::uint64_t content_hash{0U};
    std::uint64_t metadata_hash{0U};
    std::vector<ClimateBiomesSample> samples;
    /// Canonical little-endian bytes; excludes hashes to avoid self-reference.
    [[nodiscard]] core::Result<std::vector<std::uint8_t>> canonical_bytes() const;
    [[nodiscard]] core::Result<std::uint64_t> calculate_content_hash() const;
    [[nodiscard]] std::uint64_t calculate_metadata_hash() const noexcept;
    [[nodiscard]] core::Result<void> validate() const {
        if (!world_id || !world_bounds.valid() || columns == 0U || rows == 0U)
            return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                "Climate artifact identity or dimensions are invalid"});
        if (format_version != climate_biomes_format_version
            || schema_version != climate_biomes_schema_version
            || climate_configuration_schema_version != ::eldoria::generation::climate_configuration_schema_version
            || climate_algorithm_version != climate_generator_algorithm_version
            || generation_configuration_schema_version != current_configuration_schema_version
            || macro_geography_schema_version != ::eldoria::generation::macro_geography_schema_version
            || macro_geography_configuration_schema_version != ::eldoria::generation::macro_geography_configuration_schema_version)
            return core::Result<void>::failure({core::ErrorCode::unsupported,
                "Climate artifact contains an unsupported schema version"});
        if (generator_id.empty() || !generator_version.valid())
            return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                "Climate artifact generator identity is invalid"});
        if (seed_derivation_version != GenerationSeed::derivation_version)
            return core::Result<void>::failure({core::ErrorCode::unsupported,
                "Climate artifact uses an unsupported seed derivation version"});
        std::size_t expected_count{0U};
        if (!core::numeric::try_multiply(static_cast<std::size_t>(columns),
                static_cast<std::size_t>(rows), expected_count))
            return core::Result<void>::failure({core::ErrorCode::overflow,
                "Climate sample count overflows size_t"});
        if (samples.size() != expected_count)
            return core::Result<void>::failure({core::ErrorCode::invalid_state,
                "Climate sample count does not match grid dimensions"});
        for (const auto& sample : samples) {
            if (!is_valid_biome(sample.biome))
                return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                    "Climate sample contains an unknown biome code"});
            if ((sample.is_land && !is_land_biome(sample.biome))
                || (!sample.is_land && sample.biome != Biome::none))
                return core::Result<void>::failure({core::ErrorCode::invalid_state,
                    "Land/sea biome assignment is inconsistent"});
            for (const auto& season : sample.seasons) {
                if (season.temperature_milli < minimum_temperature_milli
                    || season.temperature_milli > maximum_temperature_milli
                    || season.precipitation_milli > maximum_precipitation_milli
                    || season.aridity_ppm > maximum_aridity_ppm)
                    return core::Result<void>::failure({core::ErrorCode::out_of_range,
                        "Climate sample value is outside its fixed-point range"});
            }
        }
        return core::Result<void>::success();
    }
};
[[nodiscard]] core::Result<ClimateBiomes> generate_climate_biomes(
    GenerationContext& context,
    const MacroGeographyConfiguration& geography_configuration,
    const ClimateConfig& climate_configuration);

} // namespace eldoria::generation
