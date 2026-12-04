#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/generation/generation_config.hpp"
#include "eldoria/world/geography_records.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace eldoria::generation
{

inline constexpr std::uint16_t macro_geography_format_version = 1U;
inline constexpr std::uint32_t macro_geography_schema_version = 1U;
inline constexpr std::uint32_t macro_geography_configuration_schema_version = 1U;
inline constexpr std::uint64_t no_downstream_sample = std::numeric_limits<std::uint64_t>::max();

enum class LandmassKind : std::uint8_t
{
    major = 1,
    island = 2,
    fragment = 3
};
enum class DrainageTerminal : std::uint8_t
{
    none = 0,
    ocean_outlet = 1,
    boundary_outlet = 2,
    closed_basin = 3
};

struct MacroGeographyConfiguration final
{
    std::uint32_t schema_version{macro_geography_configuration_schema_version};
    std::uint32_t columns{128U};
    std::uint32_t rows{64U};
    std::uint32_t target_land_fraction_ppm{350000U};
    std::uint32_t minimum_major_landmasses{2U};
    std::uint32_t maximum_major_landmasses{8U};
    std::uint64_t minimum_major_landmass_samples{256U};
    std::uint64_t minimum_island_samples{8U};
    std::uint32_t elevation_amplitude{100000U};
    std::uint32_t mountain_threshold_ppm{850000U};
    std::uint64_t memory_budget_bytes{536870912ULL};
    bool boundary_outlets_enabled{true};
};

struct MacroGeographySample final
{
    std::uint32_t landmass_id{0U};
    world::ContinentId continent_id{};
    std::uint32_t mountain_belt_id{0U};
    std::uint32_t basin_id{0U};
    std::int32_t elevation{0};
    std::uint64_t downstream_sample_index{no_downstream_sample};
    LandmassKind landmass_kind{LandmassKind::fragment};
    DrainageTerminal drainage_terminal{DrainageTerminal::none};
    bool is_land{false};
    bool is_mountain{false};
};

struct MacroContinentSummary final
{
    world::ContinentId id{};
    std::uint64_t sample_count{0U};
    world::GridBounds bounds{}; // Half-open envelope; may overlap other continent envelopes.
};

struct MacroGeography final
{
    world::WorldId world_id{};
    world::WorldBounds world_bounds{};
    std::uint32_t columns{0U};
    std::uint32_t rows{0U};
    std::uint32_t schema_version{macro_geography_schema_version};
    std::uint64_t seed{0U};
    std::uint32_t generation_configuration_schema_version{current_configuration_schema_version};
    std::uint32_t macro_configuration_schema_version{macro_geography_configuration_schema_version};
    std::vector<MacroContinentSummary> continents;
    std::vector<MacroGeographySample> samples;

    [[nodiscard]] std::uint64_t content_hash() const noexcept;
    [[nodiscard]] std::uint64_t
    metadata_hash(const GenerationConfiguration &generation,
                  const MacroGeographyConfiguration &configuration) const noexcept;
    [[nodiscard]] core::Result<world::GridBounds> sample_bounds(std::uint32_t column,
                                                                std::uint32_t row) const;
    [[nodiscard]] core::Result<world::GridPosition> sample_center(std::uint32_t column,
                                                                  std::uint32_t row) const;
    [[nodiscard]] core::Result<void> validate() const;
};

/// Row-major cardinal neighbors in N,E,S,W order; absent entries are world edges.
[[nodiscard]] core::Result<std::array<std::optional<std::uint64_t>, 4>>
macro_sample_neighbors(const MacroGeography &geography, std::uint32_t column, std::uint32_t row);

[[nodiscard]] core::Result<void>
validate_macro_geography_configuration(const world::WorldDefinition &world,
                                       const MacroGeographyConfiguration &configuration);

[[nodiscard]] core::Result<MacroGeography>
generate_macro_geography(const GenerationConfiguration &generation,
                         const MacroGeographyConfiguration &configuration);

} // namespace eldoria::generation
