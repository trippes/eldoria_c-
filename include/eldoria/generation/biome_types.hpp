#pragma once
#include <cstdint>
namespace eldoria::generation {
/// Stable v1 codes. Zero is reserved for sea/unclassified samples.
enum class Biome : std::uint8_t {
    none = 0U, tropical_rainforest = 1U, tropical_seasonal_forest = 2U,
    savanna = 3U, hot_desert = 4U, cold_desert = 5U,
    temperate_grassland_steppe = 6U, temperate_deciduous_forest = 7U,
    temperate_coniferous_forest = 8U, mediterranean_woodland_shrubland = 9U,
    boreal_forest_taiga = 10U, tundra = 11U, alpine = 12U
};
inline constexpr std::uint8_t biome_catalog_size = 12U;
[[nodiscard]] constexpr bool is_land_biome(Biome biome) noexcept {
    const auto code = static_cast<std::uint8_t>(biome);
    return code >= 1U && code <= biome_catalog_size;
}
[[nodiscard]] constexpr bool is_valid_biome(Biome biome) noexcept {
    return biome == Biome::none || is_land_biome(biome);
}
} // namespace eldoria::generation
