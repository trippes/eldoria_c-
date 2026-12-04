#include "eldoria/generation/climate_biomes.hpp"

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
} // namespace eldoria::generation
