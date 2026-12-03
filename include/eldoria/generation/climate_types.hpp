#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace eldoria::generation {
inline constexpr std::int32_t climate_fixed_scale = 1000;
inline constexpr std::int32_t minimum_temperature_milli = -100000;
inline constexpr std::int32_t maximum_temperature_milli = 100000;
inline constexpr std::uint32_t maximum_precipitation_milli = 100000U;
inline constexpr std::size_t climate_season_count = 4U;
inline constexpr std::uint32_t maximum_annual_precipitation_milli =
    maximum_precipitation_milli * static_cast<std::uint32_t>(climate_season_count);
inline constexpr std::uint32_t maximum_aridity_ppm = 1000000U;
inline constexpr std::uint32_t maximum_climate_coefficient = 1000000U;

/// Climate values are abstract indices, never physical Celsius or millimetres.
/// One whole index unit is represented by 1000 stored integer units.
enum class ClimateRounding : std::uint8_t {
    nearest_ties_away_from_zero = 0U
};
enum class ClimateOverflow : std::uint8_t {
    fail_generation = 0U
};
inline constexpr ClimateRounding climate_rounding = ClimateRounding::nearest_ties_away_from_zero;
inline constexpr ClimateOverflow climate_overflow = ClimateOverflow::fail_generation;
/// Signed divisions use nearest integer; exact half cases move away from zero.
/// Every intermediate operation is checked; overflow aborts the current generation.
enum class ClimateSeason : std::uint8_t { spring = 0U, summer = 1U, autumn = 2U, winter = 3U };
enum class WindDirection : std::uint8_t {
    calm = 0U, north = 1U, northeast = 2U, east = 3U, southeast = 4U,
    south = 5U, southwest = 6U, west = 7U, northwest = 8U
};
[[nodiscard]] constexpr bool is_valid_climate_season(ClimateSeason value) noexcept {
    return static_cast<std::uint8_t>(value) < climate_season_count;
}
[[nodiscard]] constexpr bool is_valid_wind_direction(WindDirection value) noexcept {
    return static_cast<std::uint8_t>(value) <= static_cast<std::uint8_t>(WindDirection::northwest);
}
struct SeasonalClimate final {
    // Fixed-point signed temperature index, scale 1000, range [-100000, 100000].
    std::int32_t temperature_milli{0};
    // Fixed-point non-negative precipitation index, scale 1000, per-season range [0, 100000].
    std::uint32_t precipitation_milli{0U};
    // Dimensionless dryness index in parts per million, range [0, 1000000].
    std::uint32_t aridity_ppm{0U};
    [[nodiscard]] friend constexpr bool operator==(const SeasonalClimate&, const SeasonalClimate&) noexcept = default;
};
using SeasonalClimateFields = std::array<SeasonalClimate, climate_season_count>;
} // namespace eldoria::generation
