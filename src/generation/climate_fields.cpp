#include "eldoria/generation/climate_fields.hpp"

#include "eldoria/core/numeric/checked_arithmetic.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace eldoria::generation {
namespace {

constexpr std::uint64_t parts_per_million = 1000000ULL;

template <typename T>
[[nodiscard]] core::Result<T> failure(core::ErrorCode code, const char* message) {
    return core::Result<T>::failure({code, message});
}

[[nodiscard]] bool round_nonnegative_ratio(
    std::uint64_t numerator, std::uint64_t denominator,
    std::uint64_t& result) noexcept {
    if (denominator == 0U) return false;
    const auto quotient = numerator / denominator;
    const auto remainder = numerator % denominator;
    const auto half_rounded_up = denominator / 2U + denominator % 2U;
    if (remainder >= half_rounded_up) {
        if (quotient == std::numeric_limits<std::uint64_t>::max()) return false;
        result = quotient + 1U;
    } else {
        result = quotient;
    }
    return true;
}

[[nodiscard]] bool same_bounds(
    const world::WorldBounds& lhs, const world::WorldBounds& rhs) noexcept {
    return lhs.min.x == rhs.min.x && lhs.min.y == rhs.min.y
        && lhs.max.x == rhs.max.x && lhs.max.y == rhs.max.y;
}

} // namespace

core::Result<ClimateGeographicFields> generate_climate_geographic_fields(
    const MacroGeography& geography, const ClimateConfig& configuration) {
    const auto config_valid = configuration.validate();
    if (!config_valid)
        return core::Result<ClimateGeographicFields>::failure(config_valid.error());
    const auto geography_valid = geography.validate();
    if (!geography_valid)
        return core::Result<ClimateGeographicFields>::failure(geography_valid.error());
    if (geography.generation_configuration_schema_version != current_configuration_schema_version)
        return failure<ClimateGeographicFields>(
            core::ErrorCode::unsupported,
            "Macro geography uses an unsupported generation configuration schema");

    std::size_t expected_count{0U};
    if (!core::numeric::try_multiply(
            static_cast<std::size_t>(geography.columns),
            static_cast<std::size_t>(geography.rows), expected_count)
        || expected_count != geography.samples.size()) {
        return failure<ClimateGeographicFields>(
            core::ErrorCode::overflow, "Climate geographic field dimensions overflow");
    }

    try {
        ClimateGeographicFields fields{};
        fields.latitude_ppm.resize(expected_count);
        fields.ocean_distance_steps.assign(expected_count, no_ocean_distance);

        const auto equator = static_cast<std::uint64_t>(configuration.equator_row_ppm);
        const auto south_extent = parts_per_million - equator;
        const auto normalization_extent = std::max(equator, south_extent);
        if (normalization_extent == 0U)
            return failure<ClimateGeographicFields>(
                core::ErrorCode::invalid_argument, "Climate equator normalization extent is zero");

        for (std::uint32_t row = 0U; row < geography.rows; ++row) {
            const auto row_center_numerator =
                (static_cast<std::uint64_t>(row) * 2U + 1U) * parts_per_million;
            const auto row_center = row_center_numerator
                / (static_cast<std::uint64_t>(geography.rows) * 2U);
            const bool north_of_equator = row_center <= equator;
            const auto distance = north_of_equator
                ? equator - row_center : row_center - equator;
            std::uint64_t normalized_distance{0U};
            if (!round_nonnegative_ratio(
                    distance * parts_per_million, normalization_extent,
                    normalized_distance)) {
                return failure<ClimateGeographicFields>(
                    core::ErrorCode::overflow, "Climate latitude normalization overflowed");
            }
            normalized_distance = std::min(normalized_distance, parts_per_million);

            bool is_northern = north_of_equator;
            if (configuration.row_zero_orientation
                == LatitudeRowOrientation::row_zero_is_southern_hemisphere) {
                is_northern = !north_of_equator;
            }
            const auto signed_latitude = static_cast<std::int32_t>(normalized_distance)
                * (is_northern ? 1 : -1);
            const auto row_offset = static_cast<std::size_t>(row) * geography.columns;
            for (std::uint32_t column = 0U; column < geography.columns; ++column)
                fields.latitude_ppm[row_offset + column] = signed_latitude;
        }

        // Multi-source BFS with a fixed N, E, S, W neighbour order. The finite
        // world has no wraparound; unreachable land retains no_ocean_distance.
        std::vector<std::size_t> frontier;
        frontier.reserve(expected_count);
        for (std::size_t index = 0U; index < expected_count; ++index) {
            if (!geography.samples[index].is_land) {
                fields.ocean_distance_steps[index] = 0U;
                frontier.push_back(index);
            }
        }

        for (std::size_t head = 0U; head < frontier.size(); ++head) {
            const auto index = frontier[head];
            const auto x = static_cast<std::uint32_t>(
                index % static_cast<std::size_t>(geography.columns));
            const auto y = static_cast<std::uint32_t>(
                index / static_cast<std::size_t>(geography.columns));
            std::uint32_t next_distance{0U};
            if (!core::numeric::try_add(
                    fields.ocean_distance_steps[index], 1U, next_distance)) {
                return failure<ClimateGeographicFields>(
                    core::ErrorCode::overflow, "Ocean distance field overflowed");
            }

            const auto visit = [&](std::size_t neighbour) {
                if (fields.ocean_distance_steps[neighbour] == no_ocean_distance) {
                    fields.ocean_distance_steps[neighbour] = next_distance;
                    frontier.push_back(neighbour);
                }
            };
            if (y > 0U) visit(index - geography.columns);
            if (x + 1U < geography.columns) visit(index + 1U);
            if (y + 1U < geography.rows) visit(index + geography.columns);
            if (x > 0U) visit(index - 1U);
        }

        return core::Result<ClimateGeographicFields>::success(std::move(fields));
    } catch (const std::bad_alloc&) {
        return failure<ClimateGeographicFields>(
            core::ErrorCode::internal_error,
            "Climate geographic field allocation failed");
    }
}

core::Result<std::vector<SeasonalTemperatureValues>>
generate_seasonal_temperature_fields(
    const MacroGeography& geography,
    const ClimateConfig& configuration,
    const ClimateGeographicFields& geographic_fields,
    const GenerationContext& context) {
    const auto config_valid = configuration.validate();
    if (!config_valid)
        return core::Result<std::vector<SeasonalTemperatureValues>>::failure(config_valid.error());
    const auto geography_valid = geography.validate();
    if (!geography_valid)
        return core::Result<std::vector<SeasonalTemperatureValues>>::failure(geography_valid.error());
    if (geography.generation_configuration_schema_version != current_configuration_schema_version)
        return failure<std::vector<SeasonalTemperatureValues>>(
            core::ErrorCode::unsupported,
            "Macro geography uses an unsupported generation configuration schema");

    if (context.configuration().seed.value() != geography.seed
        || context.world_definition().id != geography.world_id
        || !same_bounds(context.world_definition().bounds, geography.world_bounds)) {
        return failure<std::vector<SeasonalTemperatureValues>>(
            core::ErrorCode::invalid_argument,
            "Temperature generation context does not match the macro geography identity");
    }

    const auto sample_count = geography.samples.size();
    if (geographic_fields.latitude_ppm.size() != sample_count
        || geographic_fields.ocean_distance_steps.size() != sample_count) {
        return failure<std::vector<SeasonalTemperatureValues>>(
            core::ErrorCode::invalid_state,
            "Climate geographic helper fields do not match the macro sample count");
    }
    for (const auto latitude : geographic_fields.latitude_ppm) {
        if (latitude < -static_cast<std::int32_t>(parts_per_million)
            || latitude > static_cast<std::int32_t>(parts_per_million)) {
            return failure<std::vector<SeasonalTemperatureValues>>(
                core::ErrorCode::out_of_range,
                "Normalized climate latitude is outside the supported range");
        }
    }

    auto rng_result = context.create_rng("stage6.climate.temperature.v1");
    if (!rng_result)
        return core::Result<std::vector<SeasonalTemperatureValues>>::failure(rng_result.error());

    try {
        std::vector<SeasonalTemperatureValues> temperatures(sample_count);
        auto rng = std::move(rng_result).value();
        const auto amplitude = configuration.temperature_variation_amplitude_milli;
        const auto random_range = amplitude * 2U + 1U;

        for (std::size_t index = 0U; index < sample_count; ++index) {
            const auto latitude = geographic_fields.latitude_ppm[index];
            const auto absolute_latitude = static_cast<std::uint64_t>(
                latitude < 0 ? -static_cast<std::int64_t>(latitude) : latitude);
            std::uint64_t latitude_drop{0U};
            if (!round_nonnegative_ratio(
                    static_cast<std::uint64_t>(configuration.pole_temperature_drop_milli)
                        * absolute_latitude,
                    parts_per_million, latitude_drop)) {
                return failure<std::vector<SeasonalTemperatureValues>>(
                    core::ErrorCode::overflow, "Latitude temperature adjustment overflowed");
            }

            const auto& macro_sample = geography.samples[index];
            for (std::size_t season_index = 0U;
                 season_index < climate_season_count; ++season_index) {
                const auto random_value = rng.bounded(random_range);
                if (!macro_sample.is_land) {
                    temperatures[index][season_index] = 0;
                    continue;
                }

                std::uint64_t elevation_drop{0U};
                const auto elevation = static_cast<std::uint64_t>(macro_sample.elevation);
                if (!round_nonnegative_ratio(
                        elevation * configuration.elevation_lapse_numerator,
                        configuration.elevation_lapse_denominator,
                        elevation_drop)) {
                    return failure<std::vector<SeasonalTemperatureValues>>(
                        core::ErrorCode::overflow, "Elevation temperature adjustment overflowed");
                }

                const auto& season = configuration.seasons[season_index];
                std::int64_t seasonal_offset = 0;
                if (latitude > 0) {
                    seasonal_offset = season.northern_temperature_offset_milli;
                } else if (latitude < 0) {
                    seasonal_offset = season.southern_temperature_offset_milli;
                } else {
                    // At the equator, use the arithmetic mean of hemispheric
                    // seasonal offsets. Integer division rounds toward zero;
                    // the sum is bounded by the validated ClimateConfig range.
                    const auto offset_sum =
                        static_cast<std::int64_t>(season.northern_temperature_offset_milli)
                        + static_cast<std::int64_t>(season.southern_temperature_offset_milli);
                    seasonal_offset = offset_sum / 2;
                }
                const auto random_offset = static_cast<std::int64_t>(random_value)
                    - static_cast<std::int64_t>(amplitude);
                const auto temperature =
                    static_cast<std::int64_t>(configuration.equatorial_temperature_milli)
                    - static_cast<std::int64_t>(latitude_drop)
                    - static_cast<std::int64_t>(elevation_drop)
                    + static_cast<std::int64_t>(seasonal_offset)
                    + random_offset;
                if (temperature < minimum_temperature_milli
                    || temperature > maximum_temperature_milli) {
                    return failure<std::vector<SeasonalTemperatureValues>>(
                        core::ErrorCode::out_of_range,
                        "Calculated temperature is outside the supported fixed-point range");
                }
                temperatures[index][season_index] = static_cast<std::int32_t>(temperature);
            }
        }

        return core::Result<std::vector<SeasonalTemperatureValues>>::success(
            std::move(temperatures));
    } catch (const std::bad_alloc&) {
        return failure<std::vector<SeasonalTemperatureValues>>(
            core::ErrorCode::internal_error,
            "Seasonal temperature field allocation failed");
    }
}

} // namespace eldoria::generation
