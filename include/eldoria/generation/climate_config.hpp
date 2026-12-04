#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/generation/biome_types.hpp"
#include "eldoria/generation/climate_types.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
namespace eldoria::generation {
inline constexpr std::uint32_t climate_configuration_schema_version = 1U;
inline constexpr std::uint32_t climate_generator_algorithm_version = 1U;
enum class LatitudeRowOrientation : std::uint8_t {
    row_zero_is_northern_hemisphere = 0U, row_zero_is_southern_hemisphere = 1U
};
struct ClimateSeasonConfig final {
    // Hemisphere-specific phases are explicit; no implicit seasonal inversion.
    std::int32_t northern_temperature_offset_milli{0};
    std::int32_t southern_temperature_offset_milli{0};
    WindDirection prevailing_wind{WindDirection::calm};
};
/// Array position is the stable Biome code minus one; first matching rule wins.
struct BiomeThresholds final {
    std::int32_t minimum_mean_temperature_milli{minimum_temperature_milli};
    std::int32_t maximum_mean_temperature_milli{maximum_temperature_milli};
    std::uint32_t minimum_annual_precipitation_milli{0U};
    std::uint32_t maximum_annual_precipitation_milli{::eldoria::generation::maximum_annual_precipitation_milli};
    std::uint32_t minimum_aridity_ppm{0U};
    std::uint32_t maximum_aridity_ppm{::eldoria::generation::maximum_aridity_ppm};
    std::int32_t minimum_elevation{std::numeric_limits<std::int32_t>::min()};
    std::int32_t maximum_elevation{std::numeric_limits<std::int32_t>::max()};
    bool requires_mountain{false};
};
/// All v1 coefficients and biome thresholds are explicit configuration data.
/// Catalogue order is the stable tie-break for overlapping non-alpine rules.
struct ClimateConfig final {
    std::uint32_t schema_version{climate_configuration_schema_version};
    std::uint32_t algorithm_version{climate_generator_algorithm_version};
    std::uint32_t equator_row_ppm{500000U};
    LatitudeRowOrientation row_zero_orientation{LatitudeRowOrientation::row_zero_is_northern_hemisphere};
    std::int32_t equatorial_temperature_milli{30000};
    std::uint32_t pole_temperature_drop_milli{45000U};
    std::uint32_t elevation_lapse_numerator{1U};
    std::uint32_t elevation_lapse_denominator{1000U};
    std::uint32_t temperature_variation_amplitude_milli{1500U};
    std::uint32_t ocean_moisture_milli{80000U};
    std::uint32_t distance_moisture_loss_milli{1000U};
    std::uint32_t wind_moisture_transport_ppm{750000U};
    std::uint32_t orographic_lift_numerator{1U};
    std::uint32_t orographic_lift_denominator{100U};
    std::uint32_t rain_shadow_retention_ppm{350000U};
    std::uint32_t precipitation_variation_amplitude_milli{5000U};
    std::uint32_t maximum_precipitation_milli{::eldoria::generation::maximum_precipitation_milli};
    std::array<ClimateSeasonConfig, climate_season_count> seasons{{
        {0, 0, WindDirection::west}, {10000, -10000, WindDirection::west},
        {0, 0, WindDirection::west}, {-10000, 10000, WindDirection::west}
    }};
    // Thresholds are indexed by stable Biome code minus one.
    std::array<BiomeThresholds, biome_catalog_size> biome_thresholds{{
        // 1 Tropical rainforest
        {20000, maximum_temperature_milli, 280001U, maximum_annual_precipitation_milli, 0U, 300000U},
        // 2 Tropical seasonal forest
        {20000, maximum_temperature_milli, 160000U, 280000U, 0U, 650000U},
        // 3 Savanna
        {18000, maximum_temperature_milli, 60000U, 159999U, 300000U, 900000U},
        // 4 Hot desert
        {18000, maximum_temperature_milli, 0U, 59999U, 600000U, maximum_aridity_ppm},
        // 5 Cold desert
        {-30000, 10000, 0U, 100000U, 600000U, maximum_aridity_ppm},
        // 6 Temperate grassland / steppe
        {-10000, 22000, 60000U, 119999U, 0U, 450000U},
        // 7 Temperate deciduous forest
        {5000, 22000, 160000U, 350000U, 0U, 350000U},
        // 8 Temperate coniferous forest
        {-5000, 18000, 120000U, 300000U, 0U, 450000U},
        // 9 Mediterranean woodland / shrubland
        {8000, 25000, 120000U, 250000U, 451000U, 850000U},
        // 10 Boreal forest / taiga
        {-25000, 5000, 100000U, 350000U, 0U, 650000U},
        // 11 Tundra
        {minimum_temperature_milli, -20000, 0U, 180000U, 0U, maximum_aridity_ppm},
        // 12 Alpine: mountain samples are checked before the remaining catalogue.
        {minimum_temperature_milli, maximum_temperature_milli, 0U, maximum_annual_precipitation_milli,
            0U, maximum_aridity_ppm, std::numeric_limits<std::int32_t>::min(),
            std::numeric_limits<std::int32_t>::max(), true}
    }};
    [[nodiscard]] core::Result<void> validate() const {
        const auto fail = [](core::ErrorCode code, const char* message) {
            return core::Result<void>::failure({code, message});
        };
        if (schema_version != climate_configuration_schema_version
            || algorithm_version != climate_generator_algorithm_version)
            return fail(core::ErrorCode::unsupported, "Unsupported climate configuration or algorithm version");
        if (equator_row_ppm > maximum_aridity_ppm)
            return fail(core::ErrorCode::out_of_range, "Equator row must be in parts per million");
        if (static_cast<std::uint8_t>(row_zero_orientation) > 1U)
            return fail(core::ErrorCode::invalid_argument, "Invalid latitude row orientation");
        if (equatorial_temperature_milli < minimum_temperature_milli
            || equatorial_temperature_milli > maximum_temperature_milli
            || pole_temperature_drop_milli > 200000U)
            return fail(core::ErrorCode::out_of_range, "Temperature configuration is outside supported bounds");
        if (elevation_lapse_denominator == 0U || orographic_lift_denominator == 0U
            || elevation_lapse_numerator > maximum_climate_coefficient
            || orographic_lift_numerator > maximum_climate_coefficient)
            return fail(core::ErrorCode::out_of_range, "Climate coefficient is outside its supported range");
        if (temperature_variation_amplitude_milli > 200000U
            || precipitation_variation_amplitude_milli > maximum_precipitation_milli
            || precipitation_variation_amplitude_milli > this->maximum_precipitation_milli)
            return fail(core::ErrorCode::out_of_range, "Climate variation amplitude is outside supported bounds");
        if (ocean_moisture_milli > maximum_precipitation_milli
            || distance_moisture_loss_milli > maximum_precipitation_milli
            || ocean_moisture_milli > this->maximum_precipitation_milli
            || distance_moisture_loss_milli > this->maximum_precipitation_milli
            || maximum_precipitation_milli > ::eldoria::generation::maximum_precipitation_milli)
            return fail(core::ErrorCode::out_of_range, "Precipitation configuration is outside supported bounds");
        if (wind_moisture_transport_ppm > maximum_aridity_ppm
            || rain_shadow_retention_ppm > maximum_aridity_ppm)
            return fail(core::ErrorCode::out_of_range, "Moisture ratios must be in parts per million");
        for (const auto& season : seasons) {
            if (!is_valid_wind_direction(season.prevailing_wind)
                || season.northern_temperature_offset_milli < minimum_temperature_milli
                || season.northern_temperature_offset_milli > maximum_temperature_milli
                || season.southern_temperature_offset_milli < minimum_temperature_milli
                || season.southern_temperature_offset_milli > maximum_temperature_milli)
                return fail(core::ErrorCode::invalid_argument, "Invalid seasonal climate configuration");
        }
        for (const auto& rule : biome_thresholds) {
            if (rule.minimum_mean_temperature_milli > rule.maximum_mean_temperature_milli
                || rule.minimum_annual_precipitation_milli > rule.maximum_annual_precipitation_milli
                || rule.maximum_annual_precipitation_milli > maximum_annual_precipitation_milli
                || rule.minimum_aridity_ppm > rule.maximum_aridity_ppm
                || rule.maximum_aridity_ppm > maximum_aridity_ppm
                || rule.minimum_elevation > rule.maximum_elevation)
                return fail(core::ErrorCode::invalid_argument, "Invalid biome classification threshold");
        }
        if (!biome_thresholds[static_cast<std::size_t>(Biome::alpine) - 1U].requires_mountain)
            return fail(core::ErrorCode::invalid_argument, "Alpine biome must require a mountain sample");
        return core::Result<void>::success();
    }
};
} // namespace eldoria::generation
