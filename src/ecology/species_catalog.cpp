#include "eldoria/ecology/species_catalog.hpp"

#include "eldoria/core/random/deterministic_rng.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <string_view>

namespace eldoria::ecology
{
namespace
{
[[nodiscard]] std::uint64_t fnv_append(std::uint64_t hash, std::uint64_t value) noexcept
{
    for (unsigned shift = 0; shift < 64U; shift += 8U)
    {
        hash ^= (value >> shift) & 0xffU;
        hash *= 1099511628211ULL;
    }
    return hash;
}

[[nodiscard]] std::uint64_t stable_id(generation::WorldSeed seed, std::uint64_t kind,
                                      std::uint32_t ordinal) noexcept
{
    auto hash = 14695981039346656037ULL;
    hash = fnv_append(hash, seed);
    hash = fnv_append(hash, kind);
    hash = fnv_append(hash, ordinal);
    return hash == 0U ? 1U : hash;
}

[[nodiscard]] std::uint32_t range(core::random::DeterministicRng &rng, std::uint32_t low,
                                  std::uint32_t high) noexcept
{
    return low + rng.bounded(high - low + 1U);
}

[[nodiscard]] core::Result<core::random::DeterministicRng> rng_for(generation::WorldSeed seed,
                                                                   std::string_view domain)
{
    const generation::GenerationSeed derivation{seed};
    const auto stream = derivation.derive_stream(domain);
    if (!stream)
        return core::Result<core::random::DeterministicRng>::failure(stream.error());
    return core::Result<core::random::DeterministicRng>::success(
        core::random::DeterministicRng{stream.value().seed, stream.value().stream_id});
}
} // namespace

core::Result<void>
validate_species_catalog_configuration(const SpeciesCatalogConfiguration &configuration)
{
    if (configuration.maximum_species_per_kind == 0U ||
        configuration.maximum_species_per_kind > 256U ||
        configuration.plant_species_count > configuration.maximum_species_per_kind ||
        configuration.animal_species_count > configuration.maximum_species_per_kind ||
        configuration.plant_species_count == 0U || configuration.animal_species_count == 0U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Species counts must be positive and within the configured per-kind limit"});
    return core::Result<void>::success();
}

core::Result<void> validate_species_catalog(const SpeciesCatalog &catalog)
{
    if (catalog.schema_version != species_catalog_schema_version ||
        catalog.generator_version != species_generator_version || catalog.plants.empty() ||
        catalog.animals.empty() || catalog.plants.size() > 256U || catalog.animals.size() > 256U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state, "Species catalog version or content is invalid"});
    for (std::size_t i = 0; i < catalog.plants.size(); ++i)
    {
        const auto &species = catalog.plants[i];
        if (!species.id || species.temperature_min_ppm > species.temperature_max_ppm ||
            species.temperature_max_ppm > ecology_scale ||
            species.moisture_min_ppm > species.moisture_max_ppm ||
            species.moisture_max_ppm > ecology_scale ||
            species.light_preference_ppm > ecology_scale ||
            species.growth_rate_ppm > ecology_scale || species.biomass_capacity == 0U ||
            species.biomass_capacity > 0x00ffffffU || species.spread_rate_ppm > ecology_scale ||
            species.forage_value_ppm > ecology_scale)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Plant species contains invalid identity or normalized ranges"});
        for (std::size_t j = i + 1; j < catalog.plants.size(); ++j)
            if (species.id == catalog.plants[j].id)
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state, "Plant species identifiers must be unique"});
    }
    for (std::size_t i = 0; i < catalog.animals.size(); ++i)
    {
        const auto &species = catalog.animals[i];
        if (!species.id || species.temperature_min_ppm > species.temperature_max_ppm ||
            species.temperature_max_ppm > ecology_scale ||
            species.moisture_min_ppm > species.moisture_max_ppm ||
            species.moisture_max_ppm > ecology_scale ||
            static_cast<std::uint8_t>(species.trophic_role) >
                static_cast<std::uint8_t>(TrophicRole::omnivore) ||
            species.food_demand_ppm > ecology_scale ||
            species.reproduction_rate_ppm > ecology_scale ||
            species.mortality_rate_ppm > ecology_scale ||
            species.carrying_need_ppm > ecology_scale || species.spread_rate_ppm > ecology_scale ||
            species.plant_food_species.size() > 256U || species.prey_species.size() > 256U)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Animal species contains invalid identity or normalized ranges"});
        for (std::size_t j = i + 1; j < catalog.animals.size(); ++j)
            if (species.id == catalog.animals[j].id)
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state, "Animal species identifiers must be unique"});
    }
    return core::Result<void>::success();
}

std::uint64_t species_catalog_hash(const SpeciesCatalog &catalog) noexcept
{
    auto hash = 14695981039346656037ULL;
    hash = fnv_append(hash, catalog.schema_version);
    hash = fnv_append(hash, catalog.generator_version);
    hash = fnv_append(hash, catalog.world_seed);
    hash = fnv_append(hash, catalog.plants.size());
    for (const auto &p : catalog.plants)
    {
        hash = fnv_append(hash, p.id.value);
        hash = fnv_append(hash, static_cast<std::uint8_t>(p.growth_form));
        hash = fnv_append(hash, p.temperature_min_ppm);
        hash = fnv_append(hash, p.temperature_max_ppm);
        hash = fnv_append(hash, p.moisture_min_ppm);
        hash = fnv_append(hash, p.moisture_max_ppm);
        hash = fnv_append(hash, p.light_preference_ppm);
        hash = fnv_append(hash, p.growth_rate_ppm);
        hash = fnv_append(hash, p.biomass_capacity);
        hash = fnv_append(hash, p.spread_rate_ppm);
        hash = fnv_append(hash, p.forage_value_ppm);
        hash = fnv_append(hash, p.definition_version);
    }
    hash = fnv_append(hash, catalog.animals.size());
    for (const auto &a : catalog.animals)
    {
        hash = fnv_append(hash, a.id.value);
        hash = fnv_append(hash, static_cast<std::uint8_t>(a.trophic_role));
        hash = fnv_append(hash, a.temperature_min_ppm);
        hash = fnv_append(hash, a.temperature_max_ppm);
        hash = fnv_append(hash, a.moisture_min_ppm);
        hash = fnv_append(hash, a.moisture_max_ppm);
        hash = fnv_append(hash, a.habitat_preference_mask);
        hash = fnv_append(hash, a.food_demand_ppm);
        hash = fnv_append(hash, a.reproduction_rate_ppm);
        hash = fnv_append(hash, a.mortality_rate_ppm);
        hash = fnv_append(hash, a.carrying_need_ppm);
        hash = fnv_append(hash, a.definition_version);
    }
    return hash;
}

core::Result<SpeciesCatalog>
generate_species_catalog(generation::WorldSeed world_seed,
                         const SpeciesCatalogConfiguration &configuration)
{
    const auto valid = validate_species_catalog_configuration(configuration);
    if (!valid)
        return core::Result<SpeciesCatalog>::failure(valid.error());
    auto plant_rng_result = rng_for(world_seed, "stage7.ecology.species.plants.v1");
    auto animal_rng_result = rng_for(world_seed, "stage7.ecology.species.animals.v1");
    if (!plant_rng_result || !animal_rng_result)
        return core::Result<SpeciesCatalog>::failure(
            {core::ErrorCode::internal_error,
             "Unable to derive isolated species generation RNG streams"});
    auto plant_rng = std::move(plant_rng_result).value();
    auto animal_rng = std::move(animal_rng_result).value();

    SpeciesCatalog catalog{};
    catalog.world_seed = world_seed;
    catalog.plants.reserve(configuration.plant_species_count);
    catalog.animals.reserve(configuration.animal_species_count);
    constexpr std::array forms{PlantGrowthForm::ground_cover, PlantGrowthForm::herb,
                               PlantGrowthForm::shrub, PlantGrowthForm::tree};
    for (std::uint32_t i = 0; i < configuration.plant_species_count; ++i)
    {
        const auto tmin = range(plant_rng, 0U, 650'000U);
        const auto mmin = range(plant_rng, 0U, 650'000U);
        catalog.plants.push_back(
            {PlantSpeciesId{stable_id(world_seed, 1U, i)}, forms[i % forms.size()], tmin,
             range(plant_rng, tmin, ecology_scale), mmin, range(plant_rng, mmin, ecology_scale),
             range(plant_rng, 100'000U, ecology_scale), range(plant_rng, 100U, 20'000U),
             range(plant_rng, 1'000U, 1'000'000U), range(plant_rng, 10U, 100'000U),
             range(plant_rng, 1U, ecology_scale), 1U});
    }
    constexpr std::array roles{TrophicRole::herbivore, TrophicRole::carnivore,
                               TrophicRole::omnivore};
    for (std::uint32_t i = 0; i < configuration.animal_species_count; ++i)
    {
        const auto tmin = range(animal_rng, 0U, 650'000U);
        const auto mmin = range(animal_rng, 0U, 650'000U);
        catalog.animals.push_back(
            {AnimalSpeciesId{stable_id(world_seed, 2U, i)}, roles[i % roles.size()], tmin,
             range(animal_rng, tmin, ecology_scale), mmin, range(animal_rng, mmin, ecology_scale),
             1U << (1U + (i % 12U)), range(animal_rng, 1U, 100'000U),
             range(animal_rng, 1U, 100'000U), range(animal_rng, 1U, 100'000U),
             range(animal_rng, 1U, 100'000U), range(animal_rng, 1U, 50'000U), 1U});
    }
    const auto catalog_valid = validate_species_catalog(catalog);
    if (!catalog_valid)
        return core::Result<SpeciesCatalog>::failure(catalog_valid.error());
    catalog.canonical_hash = species_catalog_hash(catalog);
    return core::Result<SpeciesCatalog>::success(std::move(catalog));
}
} // namespace eldoria::ecology
