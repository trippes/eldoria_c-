#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/generation/climate_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/generation/macro_geography.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace eldoria::generation {

inline constexpr std::uint32_t no_ocean_distance =
    static_cast<std::uint32_t>(-1);

/// Per-sample geographic helper fields in the MacroGeography row-major order.
/// Latitude is signed: north is positive, south is negative; the equator is zero.
/// Ocean distance is measured in four-neighbour macro-grid steps. Sea samples are zero;
/// a world with no sea source uses no_ocean_distance for every sample.
struct ClimateGeographicFields final {
    std::vector<std::int32_t> latitude_ppm;
    std::vector<std::uint32_t> ocean_distance_steps;
};

/// Four signed fixed-point temperature indices, in ClimateSeason enum order.
using SeasonalTemperatureValues = std::array<std::int32_t, climate_season_count>;

[[nodiscard]] core::Result<ClimateGeographicFields> generate_climate_geographic_fields(
    const MacroGeography& geography,
    const ClimateConfig& configuration);

/// Produces temperatures in row-major sample order. Sea samples remain zero-valued.
/// The temperature RNG consumes exactly four values per macro sample, including sea
/// samples, so its consumption schedule is independent of the land/sea mask.
[[nodiscard]] core::Result<std::vector<SeasonalTemperatureValues>>
generate_seasonal_temperature_fields(
    const MacroGeography& geography,
    const ClimateConfig& configuration,
    const ClimateGeographicFields& geographic_fields,
    const GenerationContext& context);

} // namespace eldoria::generation
