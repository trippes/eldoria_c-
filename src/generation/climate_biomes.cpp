#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/biome_classification.hpp"
#include "eldoria/generation/climate_fields.hpp"
#include "eldoria/generation/climate_precipitation.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/generation/generation_graph.hpp"
#include "eldoria/generation/generation_stage.hpp"

#include <array>
#include <span>
#include <string_view>

#include <cstddef>
#include <cstdint>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>

namespace eldoria::generation {
namespace {
constexpr std::uint64_t fnv_offset = 14695981039346656037ULL;
constexpr std::uint64_t fnv_prime = 1099511628211ULL;

void append_byte(std::vector<std::uint8_t>& bytes, std::uint8_t value) {
    bytes.push_back(value);
}

template <typename T>
void append_little_endian(std::vector<std::uint8_t>& bytes, T value) {
    using U = std::make_unsigned_t<T>;
    const auto bits = static_cast<U>(value);
    for (std::size_t index = 0U; index < sizeof(T); ++index)
        bytes.push_back(static_cast<std::uint8_t>(bits >> (index * 8U)));
}

void hash_byte(std::uint64_t& hash, std::uint8_t value) noexcept {
    hash ^= value;
    hash *= fnv_prime;
}

template <typename T>
void hash_little_endian(std::uint64_t& hash, T value) noexcept {
    using U = std::make_unsigned_t<T>;
    const auto bits = static_cast<U>(value);
    for (std::size_t index = 0U; index < sizeof(T); ++index)
        hash_byte(hash, static_cast<std::uint8_t>(bits >> (index * 8U)));
}

void hash_string(std::uint64_t& hash, std::string_view value) noexcept {
    hash_little_endian(hash, static_cast<std::uint64_t>(value.size()));
    for (const unsigned char character : value) hash_byte(hash, character);
}
} // namespace

core::Result<std::vector<std::uint8_t>> ClimateBiomes::canonical_bytes() const {
    const auto valid = validate();
    if (!valid)
        return core::Result<std::vector<std::uint8_t>>::failure(valid.error());
    try {
        std::vector<std::uint8_t> bytes;
        if (samples.size() > (bytes.max_size() - 64U) / 50U)
            return core::Result<std::vector<std::uint8_t>>::failure({
                core::ErrorCode::overflow, "Canonical climate serialization size overflows"});
        bytes.reserve(64U + samples.size() * 50U);
        for (const unsigned char character : std::string_view{"ELDCLIM1"})
            append_byte(bytes, character);
        append_little_endian(bytes, format_version);
        append_little_endian(bytes, schema_version);
        append_little_endian(bytes, world_id.value);
        append_little_endian(bytes, world_bounds.min.x);
        append_little_endian(bytes, world_bounds.min.y);
        append_little_endian(bytes, world_bounds.max.x);
        append_little_endian(bytes, world_bounds.max.y);
        append_little_endian(bytes, columns);
        append_little_endian(bytes, rows);
        append_little_endian(bytes, static_cast<std::uint64_t>(samples.size()));
        for (const auto& sample : samples) {
            append_byte(bytes, sample.is_land ? 1U : 0U);
            for (const auto& season : sample.seasons) {
                append_little_endian(bytes, season.temperature_milli);
                append_little_endian(bytes, season.precipitation_milli);
                append_little_endian(bytes, season.aridity_ppm);
            }
            append_byte(bytes, static_cast<std::uint8_t>(sample.biome));
        }
        return core::Result<std::vector<std::uint8_t>>::success(std::move(bytes));
    } catch (const std::bad_alloc&) {
        return core::Result<std::vector<std::uint8_t>>::failure({
            core::ErrorCode::internal_error, "Canonical climate serialization allocation failed"});
    }
}

core::Result<std::uint64_t> ClimateBiomes::calculate_content_hash() const {
    const auto serialized = canonical_bytes();
    if (!serialized)
        return core::Result<std::uint64_t>::failure(serialized.error());
    std::uint64_t hash = fnv_offset;
    for (const auto byte : serialized.value()) hash_byte(hash, byte);
    return core::Result<std::uint64_t>::success(hash);
}

std::uint64_t ClimateBiomes::calculate_metadata_hash() const noexcept {
    std::uint64_t hash = fnv_offset;
    for (const unsigned char character : std::string_view{"ELDCLMET"})
        hash_byte(hash, character);
    hash_little_endian(hash, world_id.value);
    hash_little_endian(hash, format_version);
    hash_little_endian(hash, schema_version);
    hash_little_endian(hash, climate_configuration_schema_version);
    hash_little_endian(hash, climate_algorithm_version);
    hash_little_endian(hash, generation_configuration_schema_version);
    hash_string(hash, generator_id);
    hash_little_endian(hash, generator_version.major);
    hash_little_endian(hash, generator_version.minor);
    hash_little_endian(hash, generator_version.patch);
    hash_string(hash, seed_derivation_version);
    hash_little_endian(hash, macro_geography_schema_version);
    hash_little_endian(hash, macro_geography_configuration_schema_version);
    hash_little_endian(hash, seed);
    hash_little_endian(hash, macro_geography_content_hash);
    hash_little_endian(hash, macro_geography_metadata_hash);
    hash_little_endian(hash, climate_configuration_hash);
    return hash;
}

namespace {
struct ClimatePipelineState final {
    const MacroGeography* geography{nullptr};
    const MacroGeographyConfiguration& geography_configuration;
    const ClimateConfig& climate_configuration;
    ClimateGeographicFields geographic_fields{};
    std::vector<SeasonalTemperatureValues> temperatures;
    std::vector<SeasonalPrecipitationValues> precipitation;
};

std::uint64_t calculate_climate_configuration_hash(const ClimateConfig& configuration) noexcept {
    std::uint64_t hash = fnv_offset;
    for (const unsigned char character : std::string_view{"ELDCCFG1"})
        hash_byte(hash, character);
    hash_little_endian(hash, configuration.schema_version);
    hash_little_endian(hash, configuration.algorithm_version);
    hash_little_endian(hash, configuration.equator_row_ppm);
    hash_byte(hash, static_cast<std::uint8_t>(configuration.row_zero_orientation));
    hash_little_endian(hash, configuration.equatorial_temperature_milli);
    hash_little_endian(hash, configuration.pole_temperature_drop_milli);
    hash_little_endian(hash, configuration.elevation_lapse_numerator);
    hash_little_endian(hash, configuration.elevation_lapse_denominator);
    hash_little_endian(hash, configuration.temperature_variation_amplitude_milli);
    hash_little_endian(hash, configuration.ocean_moisture_milli);
    hash_little_endian(hash, configuration.distance_moisture_loss_milli);
    hash_little_endian(hash, configuration.wind_moisture_transport_ppm);
    hash_little_endian(hash, configuration.orographic_lift_numerator);
    hash_little_endian(hash, configuration.orographic_lift_denominator);
    hash_little_endian(hash, configuration.rain_shadow_retention_ppm);
    hash_little_endian(hash, configuration.precipitation_variation_amplitude_milli);
    hash_little_endian(hash, configuration.maximum_precipitation_milli);
    for (const auto& season : configuration.seasons) {
        hash_little_endian(hash, season.northern_temperature_offset_milli);
        hash_little_endian(hash, season.southern_temperature_offset_milli);
        hash_byte(hash, static_cast<std::uint8_t>(season.prevailing_wind));
    }
    for (const auto& rule : configuration.biome_thresholds) {
        hash_little_endian(hash, rule.minimum_mean_temperature_milli);
        hash_little_endian(hash, rule.maximum_mean_temperature_milli);
        hash_little_endian(hash, rule.minimum_annual_precipitation_milli);
        hash_little_endian(hash, rule.maximum_annual_precipitation_milli);
        hash_little_endian(hash, rule.minimum_aridity_ppm);
        hash_little_endian(hash, rule.maximum_aridity_ppm);
        hash_little_endian(hash, rule.minimum_elevation);
        hash_little_endian(hash, rule.maximum_elevation);
        hash_byte(hash, rule.requires_mountain ? 1U : 0U);
    }
    return hash;
}

struct SeasonalAridityInput final {
    std::int32_t temperature_milli;
    std::uint32_t precipitation_milli;
};

std::uint32_t derive_seasonal_aridity(const SeasonalAridityInput& input) noexcept {
    constexpr std::uint64_t minimum_demand_ppm = 250000U;
    constexpr std::uint64_t variable_demand_ppm = 750000U;
    constexpr std::uint64_t temperature_range =
        static_cast<std::uint64_t>(maximum_temperature_milli - minimum_temperature_milli);
    const auto normalized_temperature = static_cast<std::uint64_t>(
        static_cast<std::int64_t>(input.temperature_milli) - minimum_temperature_milli);
    const auto demand_ppm = minimum_demand_ppm
        + normalized_temperature * variable_demand_ppm / temperature_range;
    const auto moisture_demand = static_cast<std::uint64_t>(
        maximum_precipitation_milli) * demand_ppm / maximum_aridity_ppm;
    if (input.precipitation_milli >= moisture_demand) return 0U;
    return static_cast<std::uint32_t>(
        (moisture_demand - input.precipitation_milli) * maximum_aridity_ppm / moisture_demand);
}

using ClimateStageFunction = core::Result<void> (*)(
    ClimatePipelineState&, GenerationContext&);

class ClimatePipelineStage final : public GenerationStage {
public:
    ClimatePipelineStage(std::string_view stage_id,
        std::span<const std::string_view> prerequisites,
        ClimatePipelineState& state, ClimateStageFunction function) noexcept
        : id_{stage_id}, dependencies_{prerequisites}, state_{state}, function_{function} {}
    [[nodiscard]] std::string_view id() const noexcept override { return id_; }
    [[nodiscard]] std::span<const std::string_view> dependencies() const noexcept override {
        return dependencies_;
    }
    [[nodiscard]] core::Result<void> execute(GenerationContext& context) const override {
        return function_(state_, context);
    }
private:
    std::string_view id_;
    std::span<const std::string_view> dependencies_;
    ClimatePipelineState& state_;
    ClimateStageFunction function_;
};

core::Result<void> validate_climate_inputs(
    ClimatePipelineState& state, GenerationContext& context) {
    auto config = state.climate_configuration.validate();
    if (!config) return config;
    const auto input = context.output<MacroGeography>("macro_geography");
    if (!input) return core::Result<void>::failure(input.error());
    state.geography = &input.value().get();
    auto geography = state.geography->validate();
    if (!geography) return geography;
    auto macro_config = validate_macro_geography_configuration(
        context.configuration().world_definition, state.geography_configuration);
    if (!macro_config) return macro_config;
    if (state.geography->world_id != context.world_definition().id
        || state.geography->world_bounds.min.x != context.world_definition().bounds.min.x
        || state.geography->world_bounds.min.y != context.world_definition().bounds.min.y
        || state.geography->world_bounds.max.x != context.world_definition().bounds.max.x
        || state.geography->world_bounds.max.y != context.world_definition().bounds.max.y
        || state.geography->seed != context.configuration().seed.value()
        || state.geography->columns != state.geography_configuration.columns
        || state.geography->rows != state.geography_configuration.rows) {
        return core::Result<void>::failure({core::ErrorCode::invalid_state,
            "Climate inputs do not match the generation world, seed, or macro configuration"});
    }
    return core::Result<void>::success();
}

core::Result<void> build_climate_geography(
    ClimatePipelineState& state, GenerationContext&) {
    auto fields = generate_climate_geographic_fields(
        *state.geography, state.climate_configuration);
    if (!fields) return core::Result<void>::failure(fields.error());
    state.geographic_fields = std::move(fields.value());
    return core::Result<void>::success();
}

core::Result<void> build_climate_temperatures(
    ClimatePipelineState& state, GenerationContext& context) {
    auto fields = generate_seasonal_temperature_fields(
        *state.geography, state.climate_configuration, state.geographic_fields, context);
    if (!fields) return core::Result<void>::failure(fields.error());
    state.temperatures = std::move(fields.value());
    return core::Result<void>::success();
}

core::Result<void> build_climate_precipitation(
    ClimatePipelineState& state, GenerationContext& context) {
    auto fields = generate_seasonal_precipitation_fields(
        *state.geography, state.climate_configuration, state.geographic_fields, context);
    if (!fields) return core::Result<void>::failure(fields.error());
    state.precipitation = std::move(fields.value());
    return core::Result<void>::success();
}

core::Result<void> assemble_climate_artifact(
    ClimatePipelineState& state, GenerationContext& context) {
    const auto classifications = classify_biomes(
        *state.geography, state.temperatures, state.precipitation,
        state.climate_configuration);
    if (!classifications) return core::Result<void>::failure(classifications.error());

    ClimateBiomes artifact{};
    artifact.world_id = state.geography->world_id;
    artifact.world_bounds = state.geography->world_bounds;
    artifact.columns = state.geography->columns;
    artifact.rows = state.geography->rows;
    artifact.generator_version = context.configuration().generator_version;
    artifact.seed = context.configuration().seed.value();
    artifact.macro_geography_schema_version = state.geography->schema_version;
    artifact.macro_geography_configuration_schema_version =
        state.geography->macro_configuration_schema_version;
    artifact.macro_geography_content_hash = state.geography->content_hash();
    artifact.macro_geography_metadata_hash = state.geography->metadata_hash(
        context.configuration(), state.geography_configuration);
    artifact.climate_configuration_hash =
        calculate_climate_configuration_hash(state.climate_configuration);
    artifact.samples.resize(state.geography->samples.size());

    for (std::size_t index = 0U; index < artifact.samples.size(); ++index) {
        auto& output = artifact.samples[index];
        const auto& geography_sample = state.geography->samples[index];
        output.is_land = geography_sample.is_land;
        output.biome = classifications.value()[index].biome;
        for (std::size_t season = 0U; season < climate_season_count; ++season) {
            output.seasons[season].temperature_milli = state.temperatures[index][season];
            output.seasons[season].precipitation_milli = state.precipitation[index][season];
            output.seasons[season].aridity_ppm = geography_sample.is_land
                ? derive_seasonal_aridity({state.temperatures[index][season],
                    state.precipitation[index][season]}) : 0U;
        }
    }

    const auto content_hash = artifact.calculate_content_hash();
    if (!content_hash) return core::Result<void>::failure(content_hash.error());
    artifact.content_hash = content_hash.value();
    artifact.metadata_hash = artifact.calculate_metadata_hash();
    auto valid = artifact.validate();
    if (!valid) return valid;
    return context.put_output("climate_biomes", std::move(artifact));
}
} // namespace

core::Result<ClimateBiomes> generate_climate_biomes(
    GenerationContext& context,
    const MacroGeographyConfiguration& geography_configuration,
    const ClimateConfig& climate_configuration) {
    try {
        ClimatePipelineState state{nullptr, geography_configuration, climate_configuration};
        static constexpr std::array<std::string_view, 0U> no_dependencies{};
        static constexpr std::array<std::string_view, 1U> validation_dependency{"ClimateInputValidation"};
        static constexpr std::array<std::string_view, 1U> geography_dependency{"ClimateGeographicFields"};
        static constexpr std::array<std::string_view, 1U> temperature_dependency{"SeasonalTemperatureFields"};
        static const std::array<std::string_view, 1U> precipitation_dependency{"SeasonalPrecipitationFields"};
        const std::array<ClimatePipelineStage, 5U> stages{{
            {"ClimateInputValidation", no_dependencies, state, validate_climate_inputs},
            {"ClimateGeographicFields", validation_dependency, state, build_climate_geography},
            {"SeasonalTemperatureFields", geography_dependency, state, build_climate_temperatures},
            {"SeasonalPrecipitationFields", temperature_dependency, state, build_climate_precipitation},
            {"ClimateBiomesAssembly", precipitation_dependency, state, assemble_climate_artifact}
        }};
        std::array<const GenerationStage*, 5U> references{};
        for (std::size_t index = 0U; index < stages.size(); ++index)
            references[index] = &stages[index];
        const GenerationGraph graph;
        const auto execution = graph.execute(references, context);
        if (!execution) return core::Result<ClimateBiomes>::failure(execution.error());
        const auto output = context.output<ClimateBiomes>("climate_biomes");
        if (!output) return core::Result<ClimateBiomes>::failure(output.error());
        return core::Result<ClimateBiomes>::success(output.value().get());
    } catch (const std::bad_alloc&) {
        return core::Result<ClimateBiomes>::failure({
            core::ErrorCode::internal_error, "Climate artifact generation allocation failed"});
    }
}

} // namespace eldoria::generation
