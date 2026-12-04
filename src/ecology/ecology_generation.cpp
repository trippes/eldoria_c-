#include "eldoria/ecology/ecology_generation.hpp"
#include "eldoria/core/random/deterministic_rng.hpp"
#include <algorithm>
#include <limits>
namespace eldoria::ecology
{
namespace
{
std::uint64_t append(std::uint64_t h, std::uint64_t v) noexcept
{
    for (unsigned s = 0; s < 64U; s += 8U)
    {
        h ^= (v >> s) & 0xffU;
        h *= 1099511628211ULL;
    }
    return h;
}
std::uint64_t population_id(generation::WorldSeed seed, std::uint64_t sample,
                            std::uint64_t species) noexcept
{
    auto h = append(14695981039346656037ULL, seed);
    h = append(h, sample);
    h = append(h, species);
    return h == 0U ? 1U : h;
}
std::uint32_t suitability_score(std::uint32_t value, std::uint32_t low, std::uint32_t high) noexcept
{
    if (value >= low && value <= high)
        return ecology_scale;
    const auto distance = value < low ? low - value : value - high;
    return distance >= ecology_scale / 2U ? 0U : ecology_scale - distance * 2U;
}
SuitabilityClass classify(std::uint32_t score) noexcept
{
    if (score < 200'000U)
        return SuitabilityClass::unsuitable;
    if (score < 450'000U)
        return SuitabilityClass::marginal;
    if (score < 750'000U)
        return SuitabilityClass::suitable;
    return SuitabilityClass::optimal;
}
std::uint32_t seasonal_temperature(const generation::ClimateBiomesSample &climate,
                                   std::uint8_t season) noexcept
{
    const auto normalized =
        (static_cast<std::int64_t>(climate.seasons[season].temperature_milli) + 100000) * 5;
    return static_cast<std::uint32_t>(std::clamp<std::int64_t>(normalized, 0, ecology_scale));
}
std::uint32_t seasonal_moisture(const generation::ClimateBiomesSample &climate,
                                std::uint8_t season) noexcept
{
    return ecology_scale - climate.seasons[season].aridity_ppm;
}
std::uint32_t score(const PlantSpecies &species, const generation::ClimateBiomesSample &c,
                    std::uint8_t season) noexcept
{
    if (!c.is_land)
        return 0U;
    return (suitability_score(seasonal_temperature(c, season), species.temperature_min_ppm,
                              species.temperature_max_ppm) +
            suitability_score(seasonal_moisture(c, season), species.moisture_min_ppm,
                              species.moisture_max_ppm)) /
           2U;
}
std::uint32_t score(const AnimalSpecies &species, const generation::ClimateBiomesSample &c,
                    std::uint8_t season) noexcept
{
    if (!c.is_land)
        return 0U;
    const auto bit = 1U << static_cast<std::uint8_t>(c.biome);
    if ((species.habitat_preference_mask & bit) == 0U)
        return 0U;
    return (suitability_score(seasonal_temperature(c, season), species.temperature_min_ppm,
                              species.temperature_max_ppm) +
            suitability_score(seasonal_moisture(c, season), species.moisture_min_ppm,
                              species.moisture_max_ppm)) /
           2U;
}
core::Result<core::random::DeterministicRng> make_rng(std::uint64_t seed, const char *domain)
{
    generation::GenerationSeed g{seed};
    const auto stream = g.derive_stream(domain);
    if (!stream)
        return core::Result<core::random::DeterministicRng>::failure(stream.error());
    return core::Result<core::random::DeterministicRng>::success(
        core::random::DeterministicRng{stream.value().seed, stream.value().stream_id});
}
} // namespace
core::Result<EcologyGenerationArtifact>
generate_initial_ecology(const generation::MacroGeography &geography,
                         const generation::ClimateBiomes &climate,
                         const EcologyGenerationConfiguration &configuration)
{
    const auto gv = geography.validate();
    if (!gv)
        return core::Result<EcologyGenerationArtifact>::failure(gv.error());
    const auto cv = climate.validate();
    if (!cv)
        return core::Result<EcologyGenerationArtifact>::failure(cv.error());
    if (geography.world_id != climate.world_id || geography.columns != climate.columns ||
        geography.rows != climate.rows || geography.samples.size() != climate.samples.size() ||
        geography.seed != climate.seed ||
        geography.world_bounds.min.x != climate.world_bounds.min.x ||
        geography.world_bounds.min.y != climate.world_bounds.min.y ||
        geography.world_bounds.max.x != climate.world_bounds.max.x ||
        geography.world_bounds.max.y != climate.world_bounds.max.y ||
        climate.macro_geography_content_hash != geography.content_hash() ||
        climate.macro_geography_schema_version != geography.schema_version ||
        climate.macro_geography_configuration_schema_version !=
            geography.macro_configuration_schema_version ||
        climate.generation_configuration_schema_version !=
            geography.generation_configuration_schema_version)
        return core::Result<EcologyGenerationArtifact>::failure(
            {core::ErrorCode::invalid_argument,
             "Macro geography and climate artifacts do not describe the same world/grid/seed"});
    if (configuration.schema_version != ecology_generation_configuration_schema_version ||
        configuration.minimum_initial_suitability_ppm > ecology_scale ||
        configuration.animal_establishment_threshold_ppm > ecology_scale ||
        configuration.maximum_initial_animals_per_population == 0U ||
        configuration.initial_season_index > 3U)
        return core::Result<EcologyGenerationArtifact>::failure(
            {core::ErrorCode::invalid_argument,
             "Ecology generation thresholds or population cap are invalid"});
    const auto catalog_result = generate_species_catalog(geography.seed, configuration.species);
    if (!catalog_result)
        return core::Result<EcologyGenerationArtifact>::failure(catalog_result.error());
    auto plant_rng_result = make_rng(geography.seed, "stage7.ecology.distribution.plants.v1");
    auto animal_rng_result = make_rng(geography.seed, "stage7.ecology.distribution.animals.v1");
    if (!plant_rng_result || !animal_rng_result)
        return core::Result<EcologyGenerationArtifact>::failure(
            {core::ErrorCode::internal_error,
             "Unable to derive initial ecology distribution streams"});
    auto plant_rng = std::move(plant_rng_result).value();
    auto animal_rng = std::move(animal_rng_result).value();
    EcologyGenerationArtifact artifact{};
    artifact.world_id = geography.world_id;
    artifact.world_bounds = geography.world_bounds;
    artifact.macro_columns = geography.columns;
    artifact.macro_rows = geography.rows;
    artifact.macro_geography_schema_version = geography.schema_version;
    artifact.macro_configuration_schema_version = geography.macro_configuration_schema_version;
    artifact.generation_configuration_schema_version =
        geography.generation_configuration_schema_version;
    artifact.macro_geography_content_hash = geography.content_hash();
    artifact.macro_geography_metadata_hash = climate.macro_geography_metadata_hash;
    artifact.climate_schema_version = climate.schema_version;
    artifact.climate_configuration_schema_version = climate.climate_configuration_schema_version;
    artifact.climate_algorithm_version = climate.climate_algorithm_version;
    artifact.climate_content_hash = climate.content_hash;
    artifact.climate_metadata_hash = climate.metadata_hash;
    artifact.ecology_configuration_schema_version = configuration.schema_version;
    artifact.world_seed = geography.seed;
    artifact.species_catalog = std::move(catalog_result).value();
    artifact.species_catalog_schema_version = artifact.species_catalog.schema_version;
    artifact.species_generator_version = artifact.species_catalog.generator_version;
    artifact.state.macro_columns = geography.columns;
    artifact.state.season_index = configuration.initial_season_index;
    artifact.state.macro_rows = geography.rows;
    const auto cell_count = static_cast<std::uint64_t>(geography.columns) * geography.rows;
    for (std::uint64_t cell = 0; cell < cell_count; ++cell)
    {
        const auto &g = geography.samples[static_cast<std::size_t>(cell)];
        const auto &c = climate.samples[static_cast<std::size_t>(cell)];
        if (g.is_land != c.is_land)
            return core::Result<EcologyGenerationArtifact>::failure(
                {core::ErrorCode::invalid_state,
                 "Climate land/sea mask differs from macro geography"});
        for (const auto &species : artifact.species_catalog.plants)
        {
            const auto s = score(species, c, configuration.initial_season_index);
            if (s < configuration.minimum_initial_suitability_ppm)
                continue;
            const auto density = std::min(ecology_scale, s / 2U + plant_rng.bounded(s / 2U + 1U));
            const auto biomass = static_cast<std::uint32_t>(
                (static_cast<std::uint64_t>(species.biomass_capacity) * density) / ecology_scale);
            if (biomass == 0U)
                continue;
            artifact.state.plants.push_back(
                {static_cast<MacroSampleIndex>(cell), species.id, density, density / 2U, biomass,
                 0U, 0U, ecology_scale - s, HabitatSuitability{classify(s), s}});
        }
        for (const auto &species : artifact.species_catalog.animals)
        {
            const auto s = score(species, c, configuration.initial_season_index);
            if (s < configuration.animal_establishment_threshold_ppm)
                continue;
            const auto count =
                1U + animal_rng.bounded(configuration.maximum_initial_animals_per_population);
            const auto capacity =
                static_cast<std::uint64_t>(count) + 1U +
                animal_rng.bounded(configuration.maximum_initial_animals_per_population);
            artifact.state.populations.push_back(
                {PopulationId{population_id(geography.seed, cell, species.id.value)},
                 static_cast<MacroSampleIndex>(cell), species.id, count, capacity, 0U, 0U, 0U, 0U,
                 HabitatSuitability{classify(s), s}});
        }
    }
    std::sort(artifact.state.plants.begin(), artifact.state.plants.end(),
              [](const auto &a, const auto &b)
              {
                  return std::tuple{a.sample_index, a.species_id.value} <
                         std::tuple{b.sample_index, b.species_id.value};
              });
    std::sort(artifact.state.populations.begin(), artifact.state.populations.end(),
              [](const auto &a, const auto &b) { return a.id.value < b.id.value; });
    const auto state_valid = validate_ecology_state(artifact.state);
    if (!state_valid)
        return core::Result<EcologyGenerationArtifact>::failure(state_valid.error());
    auto hash = append(artifact.species_catalog.canonical_hash, ecology_state_hash(artifact.state));
    hash = append(hash, artifact.macro_geography_content_hash);
    hash = append(hash, artifact.climate_content_hash);
    artifact.canonical_hash = hash;
    auto metadata = append(14695981039346656037ULL, artifact.artifact_schema_version);
    metadata = append(metadata, artifact.ecology_configuration_schema_version);
    metadata = append(metadata, artifact.world_id.value);
    metadata = append(metadata, artifact.world_seed);
    metadata =
        append(metadata,
               static_cast<std::uint64_t>(static_cast<std::int64_t>(artifact.world_bounds.min.x)));
    metadata =
        append(metadata,
               static_cast<std::uint64_t>(static_cast<std::int64_t>(artifact.world_bounds.min.y)));
    metadata =
        append(metadata,
               static_cast<std::uint64_t>(static_cast<std::int64_t>(artifact.world_bounds.max.x)));
    metadata =
        append(metadata,
               static_cast<std::uint64_t>(static_cast<std::int64_t>(artifact.world_bounds.max.y)));
    metadata = append(metadata, artifact.macro_geography_schema_version);
    metadata = append(metadata, artifact.macro_configuration_schema_version);
    metadata = append(metadata, artifact.generation_configuration_schema_version);
    metadata = append(metadata, artifact.macro_geography_content_hash);
    metadata = append(metadata, artifact.macro_geography_metadata_hash);
    metadata = append(metadata, artifact.climate_schema_version);
    metadata = append(metadata, artifact.climate_configuration_schema_version);
    metadata = append(metadata, artifact.climate_algorithm_version);
    metadata = append(metadata, artifact.climate_content_hash);
    metadata = append(metadata, artifact.climate_metadata_hash);
    metadata = append(metadata, artifact.species_catalog_schema_version);
    metadata = append(metadata, artifact.species_generator_version);
    metadata = append(metadata, configuration.species.plant_species_count);
    metadata = append(metadata, configuration.species.animal_species_count);
    metadata = append(metadata, configuration.species.maximum_species_per_kind);
    metadata = append(metadata, configuration.minimum_initial_suitability_ppm);
    metadata = append(metadata, configuration.animal_establishment_threshold_ppm);
    metadata = append(metadata, configuration.maximum_initial_animals_per_population);
    metadata = append(metadata, configuration.initial_season_index);
    artifact.metadata_hash = metadata;
    return core::Result<EcologyGenerationArtifact>::success(std::move(artifact));
}
} // namespace eldoria::ecology
