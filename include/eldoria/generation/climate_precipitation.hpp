#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/generation/climate_fields.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace eldoria::generation {

using SeasonalPrecipitationValues = std::array<std::uint32_t, climate_season_count>;

/// Generates abstract fixed-point seasonal precipitation (scale 1000).
/// WindDirection denotes the direction air travels toward; finite-grid edges do not wrap.
[[nodiscard]] core::Result<std::vector<SeasonalPrecipitationValues>>
generate_seasonal_precipitation_fields(
    const MacroGeography& geography,
    const ClimateConfig& configuration,
    const ClimateGeographicFields& geographic_fields,
    const GenerationContext& context);

} // namespace eldoria::generation
