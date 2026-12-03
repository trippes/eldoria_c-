#pragma once
#include "eldoria/core/error.hpp"
#include <cstdint>
#include <limits>
#include <string_view>
namespace eldoria::generation {
using WorldSeed = std::uint64_t;
struct GenerationStream final {
    std::uint64_t seed{0};
    std::uint64_t stream_id{0};
    [[nodiscard]] friend constexpr bool operator==(const GenerationStream&, const GenerationStream&) noexcept = default;
};
class GenerationSeed final {
public:
    static constexpr std::string_view derivation_version = "eldoria-fnv1a64-splitmix64-v1";
    explicit constexpr GenerationSeed(WorldSeed value) noexcept : value_{value} {}
    [[nodiscard]] constexpr WorldSeed value() const noexcept { return value_; }
    [[nodiscard]] core::Result<GenerationStream> derive_stream(std::string_view domain) const {
        if (domain.empty()) return core::Result<GenerationStream>::failure({core::ErrorCode::invalid_argument, "Generation stream domain must not be empty"});
        const auto base = mix(value_ ^ hash_domain(domain));
        const auto derived_seed = mix(base ^ 0x9E3779B97F4A7C15ULL);
        const auto stream_id = mix(base ^ 0xD1B54A32D192ED03ULL) & (std::numeric_limits<std::uint64_t>::max() >> 1U);
        return core::Result<GenerationStream>::success({derived_seed, stream_id});
    }
private:
    [[nodiscard]] static constexpr std::uint64_t hash_domain(std::string_view text) noexcept {
        std::uint64_t hash = 14695981039346656037ULL;
        for (const unsigned char character : text) { hash ^= character; hash *= 1099511628211ULL; }
        return hash;
    }
    [[nodiscard]] static constexpr std::uint64_t mix(std::uint64_t value) noexcept {
        value += 0x9E3779B97F4A7C15ULL;
        value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
        return value ^ (value >> 31U);
    }
    WorldSeed value_{0};
};
} // namespace eldoria::generation
