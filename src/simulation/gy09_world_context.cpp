#include "eldoria/simulation/gy09_world_context.hpp"

#include <limits>
#include <string_view>
#include <utility>

namespace eldoria::simulation
{
namespace
{

inline constexpr std::uint64_t fnv_offset = 14695981039346656037ULL;
inline constexpr std::uint64_t fnv_prime = 1099511628211ULL;

void hash_byte(std::uint64_t &hash, std::uint8_t value) noexcept
{
    hash ^= value;
    hash *= fnv_prime;
}

template <class T> void hash_le(std::uint64_t &hash, T value) noexcept
{
    using Unsigned = std::make_unsigned_t<T>;
    const auto encoded = static_cast<Unsigned>(value);
    for (std::size_t index = 0; index < sizeof(T); ++index)
    {
        hash_byte(hash, static_cast<std::uint8_t>(encoded >> (index * 8U)));
    }
}

void hash_string(std::uint64_t &hash, std::string_view value) noexcept
{
    hash_le(hash, static_cast<std::uint64_t>(value.size()));
    for (const unsigned char character : value)
    {
        hash_byte(hash, character);
    }
}

bool same_bounds(const world::WorldBounds &left, const world::WorldBounds &right) noexcept
{
    return left.min.x == right.min.x && left.min.y == right.min.y && left.max.x == right.max.x &&
           left.max.y == right.max.y;
}

core::Result<std::uint64_t> validate_and_fingerprint(const Gy09WorldContextInput &input)
{
    if (!input.geography_world || !input.simulation_world || !input.macro_geography ||
        !input.climate_biomes || !input.species_catalog || !input.association ||
        input.resource_catalog_hash == 0)
    {
        return core::Result<std::uint64_t>::failure(
            {core::ErrorCode::invalid_argument, "GY-09 composition contains a null artifact"});
    }

    const auto world_validation = world::validate_world_definition(*input.geography_world);
    if (!world_validation)
    {
        return core::Result<std::uint64_t>::failure(world_validation.error());
    }

    const auto &geography = *input.macro_geography;
    const auto geography_validation = geography.validate();
    if (!geography_validation)
    {
        return core::Result<std::uint64_t>::failure(geography_validation.error());
    }

    const auto &climate = *input.climate_biomes;
    const auto climate_validation = climate.validate();
    if (!climate_validation)
    {
        return core::Result<std::uint64_t>::failure(climate_validation.error());
    }

    const auto species_validation = ecology::validate_species_catalog(*input.species_catalog);
    if (!species_validation)
    {
        return core::Result<std::uint64_t>::failure(species_validation.error());
    }

    const auto &geo_world = *input.geography_world;
    const auto &association = *input.association;
    if (geography.world_id != geo_world.id || climate.world_id != geo_world.id ||
        association.world != geo_world.id ||
        !same_bounds(geography.world_bounds, geo_world.bounds) ||
        !same_bounds(climate.world_bounds, geo_world.bounds) ||
        geography.columns != climate.columns || geography.rows != climate.rows ||
        geography.seed != climate.seed || geography.seed != input.species_catalog->world_seed)
    {
        return core::Result<std::uint64_t>::failure(
            {core::ErrorCode::invalid_argument,
             "GY-09 world identity, bounds, dimensions or seed mismatch"});
    }

    const auto macro_hash = geography.content_hash();
    const auto climate_hash = climate.calculate_content_hash();
    if (!climate_hash)
    {
        return core::Result<std::uint64_t>::failure(climate_hash.error());
    }

    if (climate.macro_geography_content_hash != macro_hash ||
        (climate.content_hash != 0 && climate.content_hash != climate_hash.value()))
    {
        return core::Result<std::uint64_t>::failure(
            {core::ErrorCode::invalid_state, "GY-06 artifact does not match GY-05 geography"});
    }

    const auto sample_count = static_cast<std::uint64_t>(geography.columns) * geography.rows;
    if (association.entries.size() != sample_count || sample_count == 0)
    {
        return core::Result<std::uint64_t>::failure(
            {core::ErrorCode::invalid_state, "GY-09 association coverage is incomplete"});
    }

    for (std::uint64_t index = 0; index < sample_count; ++index)
    {
        const auto &entry = association.entries[static_cast<std::size_t>(index)];
        if (entry.key.world != geo_world.id || entry.key.sample_index != index)
        {
            return core::Result<std::uint64_t>::failure(
                {core::ErrorCode::invalid_state, "GY-09 association is not canonical row-major"});
        }

        if (entry.disposition == MacroSampleDisposition::owned)
        {
            if (!entry.owner || !entry.exclusion_reason.empty())
            {
                return core::Result<std::uint64_t>::failure(
                    {core::ErrorCode::invalid_state, "GY-09 owned association entry is malformed"});
            }
        }
        else if (entry.disposition == MacroSampleDisposition::excluded)
        {
            if (entry.owner || entry.exclusion_reason.empty())
            {
                return core::Result<std::uint64_t>::failure(
                    {core::ErrorCode::invalid_state, "GY-09 exclusion entry is malformed"});
            }
        }
        else
        {
            return core::Result<std::uint64_t>::failure(
                {core::ErrorCode::unsupported, "GY-09 association disposition is unsupported"});
        }
    }

    const auto expected_association_hash = association_detail::hash(association, geography);
    if (association.canonical_hash == 0 || association.canonical_hash != expected_association_hash)
    {
        return core::Result<std::uint64_t>::failure(
            {core::ErrorCode::invalid_state, "GY-09 association canonical hash mismatch"});
    }

    auto fingerprint = fnv_offset;
    hash_le(fingerprint, geo_world.id.value);
    hash_le(fingerprint, geo_world.bounds.min.x);
    hash_le(fingerprint, geo_world.bounds.min.y);
    hash_le(fingerprint, geo_world.bounds.max.x);
    hash_le(fingerprint, geo_world.bounds.max.y);
    hash_le(fingerprint, geo_world.chunk_dimensions.width);
    hash_le(fingerprint, geo_world.chunk_dimensions.height);
    hash_string(fingerprint, input.simulation_world->calendar_definition().id);
    hash_le(fingerprint, input.simulation_world->calendar_definition().version);
    hash_le(fingerprint, input.simulation_world->calendar_definition().ticks_per_day());
    hash_le(fingerprint, geography.seed);
    hash_le(fingerprint, geography.schema_version);
    hash_le(fingerprint, geography.content_hash());
    hash_le(fingerprint, climate.schema_version);
    hash_le(fingerprint, climate_hash.value());
    hash_le(fingerprint, input.species_catalog->schema_version);
    hash_le(fingerprint, ecology::species_catalog_hash(*input.species_catalog));
    hash_le(fingerprint, input.resource_catalog_hash);
    hash_le(fingerprint, association.canonical_hash);

    if (fingerprint == 0 || fingerprint == std::numeric_limits<std::uint64_t>::max())
    {
        return core::Result<std::uint64_t>::failure(
            {core::ErrorCode::invalid_state, "GY-09 composition fingerprint is invalid"});
    }

    return core::Result<std::uint64_t>::success(fingerprint);
}

} // namespace

Gy09WorldContext::Gy09WorldContext(Gy09WorldContextInput input,
                                   std::uint64_t composition_fingerprint)
    : geography_world_{std::move(input.geography_world)},
      simulation_world_{std::move(input.simulation_world)},
      macro_geography_{std::move(input.macro_geography)},
      climate_biomes_{std::move(input.climate_biomes)},
      species_catalog_{std::move(input.species_catalog)},
      resource_catalog_hash_{input.resource_catalog_hash},
      association_{std::move(input.association)}, composition_fingerprint_{composition_fingerprint}
{
}

core::Result<std::shared_ptr<const Gy09WorldContext>>
Gy09WorldContext::create(Gy09WorldContextInput input)
{
    const auto fingerprint = validate_and_fingerprint(input);
    if (!fingerprint)
    {
        return core::Result<std::shared_ptr<const Gy09WorldContext>>::failure(fingerprint.error());
    }

    auto context = std::shared_ptr<const Gy09WorldContext>{
        new Gy09WorldContext{std::move(input), fingerprint.value()}};
    return core::Result<std::shared_ptr<const Gy09WorldContext>>::success(std::move(context));
}

} // namespace eldoria::simulation
