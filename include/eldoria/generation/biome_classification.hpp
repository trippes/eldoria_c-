#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/climate_fields.hpp"
#include "eldoria/generation/climate_precipitation.hpp"
#include "eldoria/generation/macro_geography.hpp"

#include <cstdint>
#include <vector>

namespace eldoria::generation {

struct AnnualClimateIndices final {
    std::int32_t mean_temperature_milli{0};
    std::uint32_t annual_precipitation_milli{0U};
    std::uint32_t aridity_ppm{0U};
    std::uint32_t humidity_ppm{maximum_aridity_ppm};
    [[nodiscard]] friend constexpr bool operator==(const AnnualClimateIndices&, const AnnualClimateIndices&) noexcept = default;
};

struct BiomeClassification final {
    AnnualClimateIndices climate{};
    Biome biome{Biome::none};
    [[nodiscard]] friend constexpr bool operator==(const BiomeClassification&, const BiomeClassification&) noexcept = default;
};

/// Derives annual mean temperature, total precipitation, aridity and humidity.
/// Aridity is 0..1,000,000; higher values mean drier conditions.
[[nodiscard]] core::Result<AnnualClimateIndices> derive_annual_climate_indices(
    const SeasonalTemperatureValues& temperatures,
    const SeasonalPrecipitationValues& precipitation);

/// Classifies one sample. Alpine is an elevation override; other overlaps use
/// stable Biome catalogue order. Unmatched land climates use the documented fallback.
[[nodiscard]] core::Result<Biome> classify_biome(
    const MacroGeographySample& geography_sample,
    const AnnualClimateIndices& climate,
    const ClimateConfig& configuration);

/// Produces one result per macro sample in row-major order. Sea samples are Biome::none.
[[nodiscard]] core::Result<std::vector<BiomeClassification>> classify_biomes(
    const MacroGeography& geography,
    const std::vector<SeasonalTemperatureValues>& temperatures,
    const std::vector<SeasonalPrecipitationValues>& precipitation,
    const ClimateConfig& configuration);

} // namespace eldoria::generation
