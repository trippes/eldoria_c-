#include "eldoria/generation/climate_precipitation.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>
#include <vector>

namespace eldoria::generation {
namespace {
template <typename T>
core::Result<T> fail(core::ErrorCode code, const char* message) {
    return core::Result<T>::failure({code, message});
}
bool same_bounds(const world::WorldBounds& a, const world::WorldBounds& b) noexcept {
    return a.min.x == b.min.x && a.min.y == b.min.y
        && a.max.x == b.max.x && a.max.y == b.max.y;
}
struct Wind final { int dx; int dy; };
Wind wind_vector(WindDirection d) noexcept {
    switch (d) {
    case WindDirection::north: return {0,-1};
    case WindDirection::northeast: return {1,-1};
    case WindDirection::east: return {1,0};
    case WindDirection::southeast: return {1,1};
    case WindDirection::south: return {0,1};
    case WindDirection::southwest: return {-1,1};
    case WindDirection::west: return {-1,0};
    case WindDirection::northwest: return {-1,-1};
    case WindDirection::calm: default: return {0,0};
    }
}
struct DistanceMoistureInput final {
    std::uint32_t ocean_milli;
    std::uint32_t loss_per_step_milli;
    std::uint32_t distance_steps;
};

std::uint64_t distance_moisture(const DistanceMoistureInput& input) noexcept {
    if (input.distance_steps == no_ocean_distance) return 0U;
    const auto reduction =
        static_cast<std::uint64_t>(input.loss_per_step_milli) * input.distance_steps;
    return reduction >= input.ocean_milli
        ? 0U : static_cast<std::uint64_t>(input.ocean_milli) - reduction;
}
}
core::Result<std::vector<SeasonalPrecipitationValues>>
generate_seasonal_precipitation_fields(
    const MacroGeography& geography, const ClimateConfig& configuration,
    const ClimateGeographicFields& geographic_fields, const GenerationContext& context) {
    const auto cv = configuration.validate();
    if (!cv) return core::Result<std::vector<SeasonalPrecipitationValues>>::failure(cv.error());
    const auto gv = geography.validate();
    if (!gv) return core::Result<std::vector<SeasonalPrecipitationValues>>::failure(gv.error());
    if (geography.generation_configuration_schema_version != current_configuration_schema_version)
        return fail<std::vector<SeasonalPrecipitationValues>>(core::ErrorCode::unsupported,
            "Macro geography uses an unsupported generation configuration schema");
    if (context.configuration().seed.value() != geography.seed
        || context.world_definition().id != geography.world_id
        || !same_bounds(context.world_definition().bounds, geography.world_bounds))
        return fail<std::vector<SeasonalPrecipitationValues>>(core::ErrorCode::invalid_argument,
            "Precipitation context does not match macro geography identity");
    const auto count = geography.samples.size();
    if (geographic_fields.latitude_ppm.size() != count
        || geographic_fields.ocean_distance_steps.size() != count)
        return fail<std::vector<SeasonalPrecipitationValues>>(core::ErrorCode::invalid_state,
            "Climate geographic fields do not match macro sample count");
    auto rng_result = context.create_rng("stage6.climate.precipitation.v1");
    if (!rng_result) return core::Result<std::vector<SeasonalPrecipitationValues>>::failure(rng_result.error());
    try {
        std::vector<SeasonalPrecipitationValues> output(count);
        auto rng = std::move(rng_result).value();
        const auto width = static_cast<std::size_t>(geography.columns);
        const auto height = static_cast<std::size_t>(geography.rows);
        std::vector<std::uint64_t> moisture(count, 0U);
        for (std::size_t season = 0; season < climate_season_count; ++season) {
            std::fill(moisture.begin(), moisture.end(), 0U);
            const auto wind = wind_vector(configuration.seasons[season].prevailing_wind);
            for (std::size_t pass = 0; pass < count; ++pass) {
                std::size_t x = pass % width, y = pass / width;
                if (wind.dx < 0) x = width - 1U - x;
                if (wind.dy < 0) y = height - 1U - y;
                const auto index = y * width + x;
                const auto& sample = geography.samples[index];
                const auto distance = geographic_fields.ocean_distance_steps[index];
                const auto local = distance_moisture({configuration.ocean_moisture_milli,
                    configuration.distance_moisture_loss_milli, distance});
                const auto base = sample.is_land ? local : static_cast<std::uint64_t>(configuration.ocean_moisture_milli);
                std::uint64_t upstream = 0U;
                const auto ux = static_cast<std::int64_t>(x) - wind.dx;
                const auto uy = static_cast<std::int64_t>(y) - wind.dy;
                const bool has_upstream = (wind.dx != 0 || wind.dy != 0) && ux >= 0 && uy >= 0
                    && ux < static_cast<std::int64_t>(width) && uy < static_cast<std::int64_t>(height);
                if (has_upstream) upstream = moisture[static_cast<std::size_t>(uy)*width+static_cast<std::size_t>(ux)];
                const auto transported = upstream * configuration.wind_moisture_transport_ppm / 1000000ULL;
                const bool crosses_mountain_leeward_edge = has_upstream
                    && geography.samples[static_cast<std::size_t>(uy) * width
                        + static_cast<std::size_t>(ux)].is_mountain;
                const auto retained = crosses_mountain_leeward_edge
                    ? transported * configuration.rain_shadow_retention_ppm / 1000000ULL
                    : transported;
                moisture[index] = sample.is_land ? std::min<std::uint64_t>(configuration.maximum_precipitation_milli, base + retained) : base;
                const auto draw = rng.bounded(static_cast<std::uint64_t>(configuration.precipitation_variation_amplitude_milli) * 2ULL + 1ULL);
                if (!sample.is_land || moisture[index] == 0U) { output[index][season] = 0U; continue; }
                std::uint64_t lift = 0U;
                if (has_upstream) {
                    const auto up_elev = geography.samples[static_cast<std::size_t>(uy)*width+static_cast<std::size_t>(ux)].elevation;
                    const auto rise = std::max<std::int64_t>(0, static_cast<std::int64_t>(sample.elevation)-up_elev);
                    lift = static_cast<std::uint64_t>(rise) * configuration.orographic_lift_numerator
                        / configuration.orographic_lift_denominator;
                }
                const auto raw = moisture[index] / 10ULL + std::min<std::uint64_t>(moisture[index], lift);
                const auto variation = static_cast<std::int64_t>(draw) - configuration.precipitation_variation_amplitude_milli;
                const auto adjusted = std::max<std::int64_t>(0, static_cast<std::int64_t>(std::min<std::uint64_t>(raw, 200000ULL)) + variation);
                output[index][season] = static_cast<std::uint32_t>(std::min<std::uint64_t>(configuration.maximum_precipitation_milli, static_cast<std::uint64_t>(adjusted)));
            }
        }
        return core::Result<std::vector<SeasonalPrecipitationValues>>::success(std::move(output));
    } catch (const std::bad_alloc&) {
        return fail<std::vector<SeasonalPrecipitationValues>>(core::ErrorCode::internal_error,
            "Seasonal precipitation allocation failed");
    }
}
} // namespace eldoria::generation
