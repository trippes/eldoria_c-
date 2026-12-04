#include "eldoria/generation/biome_classification.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

namespace eldoria::generation {
namespace {

template <typename T>
core::Result<T> fail(core::ErrorCode code, const char* message) {
    return core::Result<T>::failure({code, message});
}

std::int32_t round_mean_nearest_away_from_zero(std::int64_t sum) noexcept {
    constexpr std::int64_t divisor = static_cast<std::int64_t>(climate_season_count);
    if (sum >= 0) {
        return static_cast<std::int32_t>((sum + divisor / 2) / divisor);
    }
    return static_cast<std::int32_t>(-((-sum + divisor / 2) / divisor));
}

bool matches(const BiomeThresholds& rule, const MacroGeographySample& sample,
    const AnnualClimateIndices& climate) noexcept {
    return climate.mean_temperature_milli >= rule.minimum_mean_temperature_milli
        && climate.mean_temperature_milli <= rule.maximum_mean_temperature_milli
        && climate.annual_precipitation_milli >= rule.minimum_annual_precipitation_milli
        && climate.annual_precipitation_milli <= rule.maximum_annual_precipitation_milli
        && climate.aridity_ppm >= rule.minimum_aridity_ppm
        && climate.aridity_ppm <= rule.maximum_aridity_ppm
        && sample.elevation >= rule.minimum_elevation
        && sample.elevation <= rule.maximum_elevation
        && (!rule.requires_mountain || sample.is_mountain);
}

Biome classify_validated(const MacroGeographySample& sample,
    const AnnualClimateIndices& climate, const ClimateConfig& configuration) noexcept {
    if (!sample.is_land) return Biome::none;

    const auto& alpine = configuration.biome_thresholds[
        static_cast<std::size_t>(Biome::alpine) - 1U];
    if (matches(alpine, sample, climate)) return Biome::alpine;

    for (std::uint8_t code = static_cast<std::uint8_t>(Biome::tropical_rainforest);
         code < static_cast<std::uint8_t>(Biome::alpine); ++code) {
        const auto biome = static_cast<Biome>(code);
        const auto& rule = configuration.biome_thresholds[static_cast<std::size_t>(code) - 1U];
        if (matches(rule, sample, climate)) return biome;
    }

    // Explicit deterministic catch-all keeps every valid land sample classified,
    // including climates outside a deliberately narrowed user threshold table.
    return climate.mean_temperature_milli <= -20000
        ? Biome::tundra : Biome::temperate_grassland_steppe;
}

} // namespace

core::Result<AnnualClimateIndices> derive_annual_climate_indices(
    const SeasonalTemperatureValues& temperatures,
    const SeasonalPrecipitationValues& precipitation) {
    std::int64_t temperature_sum{0};
    std::uint64_t precipitation_sum{0U};
    for (std::size_t season = 0U; season < climate_season_count; ++season) {
        if (temperatures[season] < minimum_temperature_milli
            || temperatures[season] > maximum_temperature_milli
            || precipitation[season] > maximum_precipitation_milli) {
            return fail<AnnualClimateIndices>(core::ErrorCode::out_of_range,
                "Seasonal climate input is outside its fixed-point range");
        }
        temperature_sum += static_cast<std::int64_t>(temperatures[season]);
        precipitation_sum += precipitation[season];
    }

    const auto mean_temperature = round_mean_nearest_away_from_zero(temperature_sum);
    const auto normalized_temperature = static_cast<std::uint64_t>(
        static_cast<std::int64_t>(mean_temperature) - minimum_temperature_milli);
    constexpr std::uint64_t temperature_range =
        static_cast<std::uint64_t>(maximum_temperature_milli - minimum_temperature_milli);
    // Thermal moisture demand rises linearly from 25% to 100% of the
    // maximum annual precipitation envelope across the supported temperature range.
    constexpr std::uint64_t minimum_demand_ppm = 250000U;
    constexpr std::uint64_t variable_demand_ppm = 750000U;
    const auto demand_ppm = minimum_demand_ppm
        + normalized_temperature * variable_demand_ppm / temperature_range;
    const auto moisture_demand = static_cast<std::uint64_t>(
        maximum_annual_precipitation_milli) * demand_ppm / maximum_aridity_ppm;
    const auto aridity = precipitation_sum >= moisture_demand
        ? 0U
        : static_cast<std::uint32_t>(
            (moisture_demand - precipitation_sum) * maximum_aridity_ppm / moisture_demand);

    AnnualClimateIndices result{};
    result.mean_temperature_milli = mean_temperature;
    result.annual_precipitation_milli = static_cast<std::uint32_t>(precipitation_sum);
    result.aridity_ppm = aridity;
    result.humidity_ppm = maximum_aridity_ppm - aridity;
    return core::Result<AnnualClimateIndices>::success(result);
}

core::Result<Biome> classify_biome(const MacroGeographySample& geography_sample,
    const AnnualClimateIndices& climate, const ClimateConfig& configuration) {
    const auto config_valid = configuration.validate();
    if (!config_valid) return core::Result<Biome>::failure(config_valid.error());
    if (climate.mean_temperature_milli < minimum_temperature_milli
        || climate.mean_temperature_milli > maximum_temperature_milli
        || climate.annual_precipitation_milli > maximum_annual_precipitation_milli
        || climate.aridity_ppm > maximum_aridity_ppm
        || climate.humidity_ppm > maximum_aridity_ppm
        || climate.humidity_ppm != maximum_aridity_ppm - climate.aridity_ppm) {
        return fail<Biome>(core::ErrorCode::out_of_range,
            "Annual climate indices are inconsistent or outside supported bounds");
    }
    return core::Result<Biome>::success(
        classify_validated(geography_sample, climate, configuration));
}

core::Result<std::vector<BiomeClassification>> classify_biomes(
    const MacroGeography& geography,
    const std::vector<SeasonalTemperatureValues>& temperatures,
    const std::vector<SeasonalPrecipitationValues>& precipitation,
    const ClimateConfig& configuration) {
    const auto config_valid = configuration.validate();
    if (!config_valid)
        return core::Result<std::vector<BiomeClassification>>::failure(config_valid.error());
    const auto geography_valid = geography.validate();
    if (!geography_valid)
        return core::Result<std::vector<BiomeClassification>>::failure(geography_valid.error());
    if (temperatures.size() != geography.samples.size()
        || precipitation.size() != geography.samples.size()) {
        return fail<std::vector<BiomeClassification>>(core::ErrorCode::invalid_state,
            "Climate fields do not match macro geography sample count");
    }

    try {
        std::vector<BiomeClassification> output(geography.samples.size());
        for (std::size_t index = 0U; index < geography.samples.size(); ++index) {
            if (!geography.samples[index].is_land) {
                output[index].biome = Biome::none;
                continue;
            }
            auto indices = derive_annual_climate_indices(temperatures[index], precipitation[index]);
            if (!indices)
                return core::Result<std::vector<BiomeClassification>>::failure(indices.error());
            output[index].climate = indices.value();
            output[index].biome = classify_validated(
                geography.samples[index], output[index].climate, configuration);
        }
        return core::Result<std::vector<BiomeClassification>>::success(std::move(output));
    } catch (const std::bad_alloc&) {
        return fail<std::vector<BiomeClassification>>(core::ErrorCode::internal_error,
            "Biome classification allocation failed");
    }
}

} // namespace eldoria::generation
