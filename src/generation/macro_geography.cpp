#include "eldoria/generation/macro_geography.hpp"

#include "eldoria/core/numeric/checked_arithmetic.hpp"
#include "eldoria/generation/generation_graph.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <numeric>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace eldoria::generation
{
core::Result<std::array<std::optional<std::uint64_t>, 4>>
macro_sample_neighbors(const MacroGeography &geography, std::uint32_t column, std::uint32_t row)
{
    using Neighbors = std::array<std::optional<std::uint64_t>, 4>;
    if (geography.columns == 0U || geography.rows == 0U || column >= geography.columns ||
        row >= geography.rows)
        return core::Result<Neighbors>::failure(
            {core::ErrorCode::out_of_range, "Macro sample coordinate is outside the grid"});
    const auto expected =
        static_cast<std::uint64_t>(geography.columns) * static_cast<std::uint64_t>(geography.rows);
    if (geography.samples.size() != expected)
        return core::Result<Neighbors>::failure(
            {core::ErrorCode::invalid_state,
             "Macro geography sample storage does not match dimensions"});
    const auto index = static_cast<std::uint64_t>(row) * geography.columns + column;
    Neighbors result{};
    if (row > 0U)
        result[0] = index - geography.columns;
    if (column + 1U < geography.columns)
        result[1] = index + 1U;
    if (row + 1U < geography.rows)
        result[2] = index + geography.columns;
    if (column > 0U)
        result[3] = index - 1U;
    return core::Result<Neighbors>::success(result);
}

namespace
{

constexpr std::uint64_t fnv_offset = 14695981039346656037ULL;
constexpr std::uint64_t fnv_prime = 1099511628211ULL;
constexpr std::uint64_t estimated_bytes_per_sample = 88ULL;
constexpr std::uint64_t maximum_sample_count = 4'194'304ULL;

void hash_byte(std::uint64_t &hash, std::uint8_t value) noexcept
{
    hash ^= value;
    hash *= fnv_prime;
}

template <typename T> void hash_little_endian(std::uint64_t &hash, T value) noexcept
{
    using U = std::make_unsigned_t<T>;
    const auto bits = static_cast<U>(value);
    for (std::size_t i = 0; i < sizeof(T); ++i)
    {
        hash_byte(hash, static_cast<std::uint8_t>(bits >> (i * 8U)));
    }
}

void hash_string(std::uint64_t &hash, std::string_view value) noexcept
{
    hash_little_endian(hash, static_cast<std::uint64_t>(value.size()));
    for (const unsigned char ch : value)
        hash_byte(hash, ch);
}

[[nodiscard]] bool axis_extent(std::int64_t minimum, std::int64_t maximum,
                               std::uint64_t &extent) noexcept
{
    if (minimum >= maximum)
        return false;
    extent = static_cast<std::uint64_t>(maximum) - static_cast<std::uint64_t>(minimum);
    return extent != 0U;
}

[[nodiscard]] bool add_unsigned_offset(std::int64_t base, std::uint64_t offset,
                                       std::int64_t &result) noexcept
{
    if (base >= 0)
    {
        const auto available =
            static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() - base);
        if (offset > available)
            return false;
        result = base + static_cast<std::int64_t>(offset);
        return true;
    }
    const auto magnitude = static_cast<std::uint64_t>(-(base + 1)) + 1U;
    if (offset < magnitude)
    {
        result = base + static_cast<std::int64_t>(offset);
        return true;
    }
    const auto positive = offset - magnitude;
    if (positive > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        return false;
    result = static_cast<std::int64_t>(positive);
    return true;
}

[[nodiscard]] std::uint64_t partition_offset(std::uint64_t extent, std::uint32_t index,
                                             std::uint32_t count) noexcept
{
    const auto quotient = extent / count;
    const auto remainder = extent % count;
    return quotient * index + std::min<std::uint64_t>(index, remainder);
}

[[nodiscard]] core::Result<world::GridBounds>
get_sample_bounds(const world::WorldBounds &bounds, std::uint32_t columns, std::uint32_t rows,
                  std::uint32_t column, std::uint32_t row)
{
    if (!bounds.valid() || columns == 0U || rows == 0U || column >= columns || row >= rows)
    {
        return core::Result<world::GridBounds>::failure(
            {core::ErrorCode::out_of_range, "Macro sample address is invalid"});
    }
    std::uint64_t width{0U}, height{0U};
    if (!axis_extent(bounds.min.x, bounds.max.x, width) ||
        !axis_extent(bounds.min.y, bounds.max.y, height))
    {
        return core::Result<world::GridBounds>::failure(
            {core::ErrorCode::overflow, "World extent cannot be represented"});
    }
    const auto x0 = partition_offset(width, column, columns);
    const auto x1 = partition_offset(width, column + 1U, columns);
    const auto y0 = partition_offset(height, row, rows);
    const auto y1 = partition_offset(height, row + 1U, rows);
    world::GridBounds sample{};
    if (!add_unsigned_offset(bounds.min.x, x0, sample.min.x) ||
        !add_unsigned_offset(bounds.min.x, x1, sample.max.x) ||
        !add_unsigned_offset(bounds.min.y, y0, sample.min.y) ||
        !add_unsigned_offset(bounds.min.y, y1, sample.max.y) || !sample.valid())
    {
        return core::Result<world::GridBounds>::failure(
            {core::ErrorCode::overflow, "Macro sample partition is empty or out of range"});
    }
    return core::Result<world::GridBounds>::success(sample);
}

struct BuildState final
{
    MacroGeography artifact;
    MacroGeographyConfiguration configuration;
};

using BuildHandle = std::shared_ptr<BuildState>;

[[nodiscard]] core::Result<BuildHandle> previous_state(const GenerationContext &context,
                                                       std::string_view key)
{
    const auto output = context.output<BuildHandle>(key);
    if (!output)
        return core::Result<BuildHandle>::failure(output.error());
    return core::Result<BuildHandle>::success(output.value().get());
}

[[nodiscard]] core::Result<void> publish_state(GenerationContext &context, std::string key,
                                               const BuildHandle &state)
{
    return context.put_output<BuildHandle>(std::move(key), state);
}

[[nodiscard]] std::uint32_t interpolate_noise(const std::vector<std::uint32_t> &coarse,
                                              std::uint32_t coarse_columns,
                                              std::uint32_t coarse_rows, std::uint32_t column,
                                              std::uint32_t row, std::uint32_t columns,
                                              std::uint32_t rows) noexcept
{
    const auto x_scaled = static_cast<std::uint64_t>(column) * (coarse_columns - 1U);
    const auto y_scaled = static_cast<std::uint64_t>(row) * (coarse_rows - 1U);
    const auto x0 = static_cast<std::uint32_t>(x_scaled / (columns - 1U));
    const auto y0 = static_cast<std::uint32_t>(y_scaled / (rows - 1U));
    const auto x_rem = x_scaled % (columns - 1U);
    const auto y_rem = y_scaled % (rows - 1U);
    const auto x1 = std::min(x0 + 1U, coarse_columns - 1U);
    const auto y1 = std::min(y0 + 1U, coarse_rows - 1U);
    const auto at = [&coarse, coarse_columns](std::uint32_t x, std::uint32_t y)
    { return coarse[static_cast<std::size_t>(y) * coarse_columns + x]; };
    const auto top = static_cast<std::uint64_t>(at(x0, y0)) * (columns - 1U - x_rem) +
                     static_cast<std::uint64_t>(at(x1, y0)) * x_rem;
    const auto bottom = static_cast<std::uint64_t>(at(x0, y1)) * (columns - 1U - x_rem) +
                        static_cast<std::uint64_t>(at(x1, y1)) * x_rem;
    const auto horizontal = static_cast<std::uint64_t>(columns - 1U);
    const auto top_value = top / horizontal;
    const auto bottom_value = bottom / horizontal;
    const auto vertical = static_cast<std::uint64_t>(rows - 1U);
    return static_cast<std::uint32_t>((top_value * (vertical - y_rem) + bottom_value * y_rem) /
                                      vertical);
}

class MacroStage final : public GenerationStage
{
  public:
    MacroStage(std::string_view stage_id, std::span<const std::string_view> prerequisites,
               const GenerationConfiguration &generation,
               const MacroGeographyConfiguration &configuration)
        : id_{stage_id}, dependencies_{prerequisites}, generation_{generation},
          configuration_{configuration}
    {
    }

    [[nodiscard]] std::string_view id() const noexcept override
    {
        return id_;
    }
    [[nodiscard]] std::span<const std::string_view> dependencies() const noexcept override
    {
        return dependencies_;
    }
    [[nodiscard]] core::Result<void> execute(GenerationContext &context) const override
    {
        const auto fail = [](core::ErrorCode code, std::string message)
        { return core::Result<void>::failure({code, std::move(message)}); };
        if (id_ == "InputValidation")
        {
            const auto generation_valid = generation_.validate();
            if (!generation_valid)
                return core::Result<void>::failure(generation_valid.error());
            const auto config_valid = validate_macro_geography_configuration(
                generation_.world_definition, configuration_);
            if (!config_valid)
                return config_valid;
            auto state = std::make_shared<BuildState>();
            state->configuration = configuration_;
            state->artifact.world_id = generation_.world_definition.id;
            state->artifact.world_bounds = generation_.world_definition.bounds;
            state->artifact.columns = configuration_.columns;
            state->artifact.rows = configuration_.rows;
            state->artifact.seed = generation_.seed.value();
            state->artifact.generation_configuration_schema_version =
                generation_.configuration_schema_version;
            state->artifact.macro_configuration_schema_version = configuration_.schema_version;
            return publish_state(context, "stage5.input", state);
        }

        const auto prior_key = dependencies_.empty() ? std::string_view{} : dependencies_.front();
        const auto prior = previous_state(context, output_key(prior_key));
        if (!prior)
            return core::Result<void>::failure(prior.error());
        const auto state = prior.value();

        if (id_ == "MacroDomainPartition")
        {
            std::size_t count{0U};
            if (!core::numeric::try_multiply(static_cast<std::size_t>(configuration_.columns),
                                             static_cast<std::size_t>(configuration_.rows), count))
            {
                return fail(core::ErrorCode::overflow, "Macro sample count overflow");
            }
            try
            {
                state->artifact.samples.resize(count);
            }
            catch (const std::bad_alloc &)
            {
                return fail(core::ErrorCode::out_of_range,
                            "Macro geography sample allocation exceeded available memory");
            }
            return publish_state(context, "stage5.domain", state);
        }

        if (id_ == "LandSeaField")
        {
            auto rng_result = context.create_rng("stage5.land-sea.v1");
            if (!rng_result)
                return core::Result<void>::failure(rng_result.error());
            auto rng = rng_result.value();
            constexpr std::uint32_t coarse_columns = 9U;
            constexpr std::uint32_t coarse_rows = 5U;
            std::vector<std::uint32_t> coarse(coarse_columns * coarse_rows);
            for (auto &value : coarse)
                value = rng.next_u32();
            std::vector<std::uint32_t> noise(state->artifact.samples.size());
            std::vector<std::uint64_t> order(state->artifact.samples.size());
            for (std::uint32_t y = 0; y < configuration_.rows; ++y)
            {
                for (std::uint32_t x = 0; x < configuration_.columns; ++x)
                {
                    const auto index = static_cast<std::size_t>(y) * configuration_.columns + x;
                    noise[index] = interpolate_noise(coarse, coarse_columns, coarse_rows, x, y,
                                                     configuration_.columns, configuration_.rows);
                    order[index] = static_cast<std::uint64_t>(index);
                }
            }
            std::sort(order.begin(), order.end(),
                      [&noise](std::uint64_t lhs, std::uint64_t rhs)
                      {
                          if (noise[static_cast<std::size_t>(lhs)] !=
                              noise[static_cast<std::size_t>(rhs)])
                              return noise[static_cast<std::size_t>(lhs)] >
                                     noise[static_cast<std::size_t>(rhs)];
                          return lhs < rhs;
                      });
            const auto count = static_cast<std::uint64_t>(order.size());
            const auto land_count =
                (count * configuration_.target_land_fraction_ppm + 500000U) / 1000000U;
            for (std::uint64_t i = 0; i < land_count; ++i)
                state->artifact
                    .samples[static_cast<std::size_t>(order[static_cast<std::size_t>(i)])]
                    .is_land = true;
            return publish_state(context, "stage5.land-sea", state);
        }

        if (id_ == "LandmassClassification")
        {
            auto &samples = state->artifact.samples;
            struct Component final
            {
                std::uint64_t area;
                std::uint64_t first;
            };
            std::vector<Component> components;
            std::vector<std::uint64_t> queue;
            queue.reserve(samples.size());
            for (std::uint64_t start = 0; start < samples.size(); ++start)
            {
                auto &sample = samples[static_cast<std::size_t>(start)];
                if (!sample.is_land || sample.landmass_id != 0U)
                    continue;
                if (components.size() >= std::numeric_limits<std::uint32_t>::max() - 1ULL)
                    return fail(core::ErrorCode::overflow, "Landmass component ID space exhausted");
                const auto temporary_id = static_cast<std::uint32_t>(components.size() + 1U);
                queue.clear();
                queue.push_back(start);
                sample.landmass_id = temporary_id;
                for (std::size_t cursor = 0; cursor < queue.size(); ++cursor)
                {
                    const auto current = queue[cursor];
                    const auto x = static_cast<std::uint32_t>(current % configuration_.columns);
                    const auto y = static_cast<std::uint32_t>(current / configuration_.columns);
                    const std::array<std::uint64_t, 4> neighbors{
                        x > 0U ? current - 1U : no_downstream_sample,
                        x + 1U < configuration_.columns ? current + 1U : no_downstream_sample,
                        y > 0U ? current - configuration_.columns : no_downstream_sample,
                        y + 1U < configuration_.rows ? current + configuration_.columns
                                                     : no_downstream_sample};
                    for (const auto neighbor : neighbors)
                    {
                        if (neighbor == no_downstream_sample)
                            continue;
                        auto &adjacent = samples[static_cast<std::size_t>(neighbor)];
                        if (adjacent.is_land && adjacent.landmass_id == 0U)
                        {
                            adjacent.landmass_id = temporary_id;
                            queue.push_back(neighbor);
                        }
                    }
                }
                components.push_back({static_cast<std::uint64_t>(queue.size()), start});
            }
            std::vector<std::uint32_t> remap(components.size() + 1U, 0U);
            std::vector<std::size_t> sorted(components.size());
            std::iota(sorted.begin(), sorted.end(), 0U);
            std::sort(sorted.begin(), sorted.end(),
                      [&components](std::size_t lhs, std::size_t rhs)
                      {
                          if (components[lhs].area != components[rhs].area)
                              return components[lhs].area > components[rhs].area;
                          return components[lhs].first < components[rhs].first;
                      });
            std::uint32_t major_count{0U};
            for (std::size_t rank = 0; rank < sorted.size(); ++rank)
            {
                const auto old_id = static_cast<std::uint32_t>(sorted[rank] + 1U);
                const auto new_id = static_cast<std::uint32_t>(rank + 1U);
                remap[old_id] = new_id;
                const auto area = components[sorted[rank]].area;
                if (area >= configuration_.minimum_major_landmass_samples)
                    ++major_count;
            }
            for (auto &sample : samples)
            {
                if (!sample.is_land)
                    continue;
                const auto old_id = sample.landmass_id;
                sample.landmass_id = remap[old_id];
                const auto area = components[old_id - 1U].area;
                sample.landmass_kind =
                    area >= configuration_.minimum_major_landmass_samples ? LandmassKind::major
                    : area >= configuration_.minimum_island_samples       ? LandmassKind::island
                                                                          : LandmassKind::fragment;
            }
            if (major_count < configuration_.minimum_major_landmasses ||
                major_count > configuration_.maximum_major_landmasses)
            {
                return fail(core::ErrorCode::invalid_state,
                            "Generated major landmass count is outside the configured range");
            }
            struct ContinentExtent final
            {
                std::uint32_t min_column{std::numeric_limits<std::uint32_t>::max()};
                std::uint32_t min_row{std::numeric_limits<std::uint32_t>::max()};
                std::uint32_t max_column{0U};
                std::uint32_t max_row{0U};
                std::uint64_t sample_count{0U};
                bool found{false};
            };
            std::vector<ContinentExtent> extents(static_cast<std::size_t>(major_count) + 1U);
            for (std::size_t index = 0; index < samples.size(); ++index)
            {
                auto &sample = samples[index];
                if (!sample.is_land || sample.landmass_kind != LandmassKind::major)
                {
                    sample.continent_id = {};
                    continue;
                }
                if (sample.landmass_id == 0U || sample.landmass_id > major_count)
                    return fail(core::ErrorCode::invalid_state,
                                "Major landmass ordering cannot be mapped to ContinentId");
                sample.continent_id = world::ContinentId{sample.landmass_id};
                auto &extent = extents[sample.landmass_id];
                const auto column = static_cast<std::uint32_t>(index % configuration_.columns);
                const auto row = static_cast<std::uint32_t>(index / configuration_.columns);
                extent.min_column = std::min(extent.min_column, column);
                extent.min_row = std::min(extent.min_row, row);
                extent.max_column = std::max(extent.max_column, column);
                extent.max_row = std::max(extent.max_row, row);
                ++extent.sample_count;
                extent.found = true;
            }
            auto &continent_summaries = state->artifact.continents;
            continent_summaries.clear();
            continent_summaries.reserve(major_count);
            for (std::uint32_t id = 1U; id <= major_count; ++id)
            {
                const auto &extent = extents[id];
                if (!extent.found)
                    return fail(core::ErrorCode::invalid_state,
                                "Major landmass has no sample extent");
                const auto first_cell =
                    get_sample_bounds(state->artifact.world_bounds, configuration_.columns,
                                      configuration_.rows, extent.min_column, extent.min_row);
                const auto last_cell =
                    get_sample_bounds(state->artifact.world_bounds, configuration_.columns,
                                      configuration_.rows, extent.max_column, extent.max_row);
                if (!first_cell)
                    return core::Result<void>::failure(first_cell.error());
                if (!last_cell)
                    return core::Result<void>::failure(last_cell.error());
                continent_summaries.push_back({world::ContinentId{id},
                                               extent.sample_count,
                                               {first_cell.value().min, last_cell.value().max}});
            }
            return publish_state(context, "stage5.landmasses", state);
        }

        if (id_ == "MacroReliefField")
        {
            auto rng_result = context.create_rng("stage5.macro-relief.v1");
            if (!rng_result)
                return core::Result<void>::failure(rng_result.error());
            auto rng = rng_result.value();
            constexpr std::uint32_t coarse_columns = 9U;
            constexpr std::uint32_t coarse_rows = 5U;
            std::vector<std::uint32_t> coarse(coarse_columns * coarse_rows);
            for (auto &value : coarse)
                value = rng.next_u32();
            const auto amplitude = configuration_.elevation_amplitude;
            for (std::uint32_t y = 0; y < configuration_.rows; ++y)
            {
                for (std::uint32_t x = 0; x < configuration_.columns; ++x)
                {
                    const auto index = static_cast<std::size_t>(y) * configuration_.columns + x;
                    auto &sample = state->artifact.samples[index];
                    const auto broad =
                        interpolate_noise(coarse, coarse_columns, coarse_rows, x, y,
                                          configuration_.columns, configuration_.rows);
                    const auto fine = rng.bounded(amplitude / 8U + 1U);
                    const auto relief = static_cast<std::uint64_t>(broad) * amplitude /
                                        std::numeric_limits<std::uint32_t>::max();
                    const auto detail = static_cast<std::int64_t>(fine) -
                                        static_cast<std::int64_t>(amplitude / 16U);
                    const auto value = static_cast<std::int64_t>(relief) + detail;
                    sample.elevation =
                        sample.is_land ? static_cast<std::int32_t>(std::max<std::int64_t>(0, value))
                                       : -static_cast<std::int32_t>(std::max<std::int64_t>(
                                             1, static_cast<std::int64_t>(amplitude) - value));
                }
            }
            return publish_state(context, "stage5.relief", state);
        }

        if (id_ == "MountainBelts")
        {
            auto rng_result = context.create_rng("stage5.mountain-belts.v1");
            if (!rng_result)
                return core::Result<void>::failure(rng_result.error());
            auto rng = rng_result.value();
            constexpr std::uint32_t coarse_columns = 9U;
            constexpr std::uint32_t coarse_rows = 5U;
            std::vector<std::uint32_t> coarse(coarse_columns * coarse_rows);
            for (auto &value : coarse)
                value = rng.next_u32();
            const auto threshold =
                static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max()) *
                configuration_.mountain_threshold_ppm / 1000000U;
            for (std::uint32_t y = 0; y < configuration_.rows; ++y)
            {
                for (std::uint32_t x = 0; x < configuration_.columns; ++x)
                {
                    const auto index = static_cast<std::size_t>(y) * configuration_.columns + x;
                    auto &sample = state->artifact.samples[index];
                    if (!sample.is_land)
                        continue;
                    const auto ridge_signal =
                        interpolate_noise(coarse, coarse_columns, coarse_rows, x, y,
                                          configuration_.columns, configuration_.rows);
                    sample.is_mountain =
                        sample.elevation >= static_cast<std::int32_t>(
                                                configuration_.elevation_amplitude * 3U / 5U) &&
                        ridge_signal >= threshold;
                }
            }
            struct BeltComponent final
            {
                std::uint64_t area;
                std::uint64_t first;
            };
            std::vector<BeltComponent> belts;
            std::vector<std::uint64_t> belt_queue;
            belt_queue.reserve(state->artifact.samples.size());
            auto &mountain_samples = state->artifact.samples;
            for (std::uint64_t start = 0; start < mountain_samples.size(); ++start)
            {
                auto &sample = mountain_samples[static_cast<std::size_t>(start)];
                if (!sample.is_mountain || sample.mountain_belt_id != 0U)
                    continue;
                if (belts.size() >= std::numeric_limits<std::uint32_t>::max() - 1ULL)
                    return fail(core::ErrorCode::overflow, "Mountain belt ID space exhausted");
                const auto temporary_id = static_cast<std::uint32_t>(belts.size() + 1U);
                belt_queue.clear();
                belt_queue.push_back(start);
                sample.mountain_belt_id = temporary_id;
                for (std::size_t cursor = 0; cursor < belt_queue.size(); ++cursor)
                {
                    const auto current = belt_queue[cursor];
                    const auto x = static_cast<std::uint32_t>(current % configuration_.columns);
                    const auto y = static_cast<std::uint32_t>(current / configuration_.columns);
                    const std::array<std::uint64_t, 4> neighbors{
                        x > 0U ? current - 1U : no_downstream_sample,
                        x + 1U < configuration_.columns ? current + 1U : no_downstream_sample,
                        y > 0U ? current - configuration_.columns : no_downstream_sample,
                        y + 1U < configuration_.rows ? current + configuration_.columns
                                                     : no_downstream_sample};
                    for (const auto neighbor : neighbors)
                    {
                        if (neighbor == no_downstream_sample)
                            continue;
                        auto &adjacent = mountain_samples[static_cast<std::size_t>(neighbor)];
                        if (adjacent.is_mountain && adjacent.mountain_belt_id == 0U)
                        {
                            adjacent.mountain_belt_id = temporary_id;
                            belt_queue.push_back(neighbor);
                        }
                    }
                }
                belts.push_back({static_cast<std::uint64_t>(belt_queue.size()), start});
            }
            std::vector<std::size_t> belt_order(belts.size());
            std::iota(belt_order.begin(), belt_order.end(), 0U);
            std::sort(belt_order.begin(), belt_order.end(),
                      [&belts](std::size_t lhs, std::size_t rhs)
                      {
                          if (belts[lhs].area != belts[rhs].area)
                              return belts[lhs].area > belts[rhs].area;
                          return belts[lhs].first < belts[rhs].first;
                      });
            std::vector<std::uint32_t> belt_remap(belts.size() + 1U, 0U);
            for (std::size_t rank = 0; rank < belt_order.size(); ++rank)
                belt_remap[belt_order[rank] + 1U] = static_cast<std::uint32_t>(rank + 1U);
            for (auto &sample : mountain_samples)
                if (sample.is_mountain)
                    sample.mountain_belt_id = belt_remap[sample.mountain_belt_id];
            return publish_state(context, "stage5.mountains", state);
        }

        if (id_ == "DrainageAndBasins")
        {
            auto &samples = state->artifact.samples;
            std::vector<std::uint64_t> order;
            order.reserve(samples.size());
            for (std::uint64_t i = 0; i < samples.size(); ++i)
                if (samples[static_cast<std::size_t>(i)].is_land)
                    order.push_back(i);
            std::sort(order.begin(), order.end(),
                      [&samples](std::uint64_t lhs, std::uint64_t rhs)
                      {
                          const auto &a = samples[static_cast<std::size_t>(lhs)];
                          const auto &b = samples[static_cast<std::size_t>(rhs)];
                          if (a.elevation != b.elevation)
                              return a.elevation < b.elevation;
                          return lhs < rhs;
                      });
            for (const auto index : order)
            {
                auto &sample = samples[static_cast<std::size_t>(index)];
                const auto x = static_cast<std::uint32_t>(index % configuration_.columns);
                const auto y = static_cast<std::uint32_t>(index / configuration_.columns);
                const std::array<std::uint64_t, 4> neighbors{
                    x > 0U ? index - 1U : no_downstream_sample,
                    x + 1U < configuration_.columns ? index + 1U : no_downstream_sample,
                    y > 0U ? index - configuration_.columns : no_downstream_sample,
                    y + 1U < configuration_.rows ? index + configuration_.columns
                                                 : no_downstream_sample};
                std::uint64_t sea_neighbor = no_downstream_sample;
                std::uint64_t lower_neighbor = no_downstream_sample;
                for (const auto neighbor : neighbors)
                {
                    if (neighbor == no_downstream_sample)
                        continue;
                    const auto &adjacent = samples[static_cast<std::size_t>(neighbor)];
                    if (!adjacent.is_land)
                    {
                        if (sea_neighbor == no_downstream_sample || neighbor < sea_neighbor)
                            sea_neighbor = neighbor;
                    }
                    else if (adjacent.elevation < sample.elevation ||
                             (adjacent.elevation == sample.elevation && neighbor < index))
                    {
                        if (lower_neighbor == no_downstream_sample)
                            lower_neighbor = neighbor;
                        else
                        {
                            const auto &current = samples[static_cast<std::size_t>(lower_neighbor)];
                            if (adjacent.elevation < current.elevation ||
                                (adjacent.elevation == current.elevation &&
                                 neighbor < lower_neighbor))
                                lower_neighbor = neighbor;
                        }
                    }
                }
                if (sea_neighbor != no_downstream_sample)
                {
                    sample.downstream_sample_index = sea_neighbor;
                    sample.drainage_terminal = DrainageTerminal::ocean_outlet;
                }
                else if (configuration_.boundary_outlets_enabled &&
                         (x == 0U || y == 0U || x + 1U == configuration_.columns ||
                          y + 1U == configuration_.rows))
                {
                    sample.drainage_terminal = DrainageTerminal::boundary_outlet;
                }
                else if (lower_neighbor != no_downstream_sample)
                {
                    sample.downstream_sample_index = lower_neighbor;
                }
                else
                {
                    sample.drainage_terminal = DrainageTerminal::closed_basin;
                }
            }
            std::uint32_t next_basin_id{1U};
            for (const auto index : order)
            {
                auto &sample = samples[static_cast<std::size_t>(index)];
                if (sample.drainage_terminal == DrainageTerminal::ocean_outlet)
                {
                    sample.basin_id = 0U;
                }
                else if (sample.drainage_terminal == DrainageTerminal::boundary_outlet ||
                         sample.drainage_terminal == DrainageTerminal::closed_basin)
                {
                    if (next_basin_id == 0U)
                        return fail(core::ErrorCode::overflow, "Drainage basin ID space exhausted");
                    sample.basin_id = next_basin_id++;
                }
                else
                {
                    const auto downstream = sample.downstream_sample_index;
                    if (downstream >= samples.size())
                        return fail(core::ErrorCode::invalid_state,
                                    "Drainage edge target is invalid");
                    const auto &target = samples[static_cast<std::size_t>(downstream)];
                    sample.basin_id = target.is_land ? target.basin_id : 0U;
                }
            }
            return publish_state(context, "stage5.drainage", state);
        }

        if (id_ == "GeographyValidation")
        {
            const auto valid = state->artifact.validate();
            if (!valid)
                return valid;
            return publish_state(context, "stage5.validated", state);
        }

        if (id_ == "MacroGeographyAssembly")
        {
            auto artifact = std::make_shared<MacroGeography>(std::move(state->artifact));
            return context.put_output<std::shared_ptr<MacroGeography>>("macro_geography",
                                                                       std::move(artifact));
        }
        return fail(core::ErrorCode::unsupported, "Unknown macro geography generation stage");
    }

  private:
    [[nodiscard]] static std::string output_key(std::string_view stage_id)
    {
        if (stage_id == "InputValidation")
            return "stage5.input";
        if (stage_id == "MacroDomainPartition")
            return "stage5.domain";
        if (stage_id == "LandSeaField")
            return "stage5.land-sea";
        if (stage_id == "LandmassClassification")
            return "stage5.landmasses";
        if (stage_id == "MacroReliefField")
            return "stage5.relief";
        if (stage_id == "MountainBelts")
            return "stage5.mountains";
        if (stage_id == "DrainageAndBasins")
            return "stage5.drainage";
        if (stage_id == "GeographyValidation")
            return "stage5.validated";
        return {};
    }

    std::string_view id_;
    std::span<const std::string_view> dependencies_;
    const GenerationConfiguration &generation_;
    const MacroGeographyConfiguration &configuration_;
};

} // namespace

core::Result<void>
validate_macro_geography_configuration(const world::WorldDefinition &world,
                                       const MacroGeographyConfiguration &configuration)
{
    const auto world_valid = world::validate_world_definition(world);
    if (!world_valid)
        return world_valid;
    if (configuration.schema_version != macro_geography_configuration_schema_version)
        return core::Result<void>::failure(
            {core::ErrorCode::unsupported,
             "Unsupported macro geography configuration schema version"});
    if (configuration.columns < 8U || configuration.rows < 4U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Macro sample dimensions must be at least 8 by 4"});
    std::uint64_t width{0U}, height{0U};
    if (!axis_extent(world.bounds.min.x, world.bounds.max.x, width) ||
        !axis_extent(world.bounds.min.y, world.bounds.max.y, height))
        return core::Result<void>::failure(
            {core::ErrorCode::overflow, "World bounds extent is not representable"});
    if (configuration.columns > width || configuration.rows > height)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Macro sample dimensions create empty world partitions"});
    const auto count = static_cast<std::uint64_t>(configuration.columns) * configuration.rows;
    if (count > maximum_sample_count)
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range,
             "Macro sample count exceeds the configured safety ceiling"});
    const auto sample_working_bytes = count * estimated_bytes_per_sample;
    const auto continent_summary_bytes =
        static_cast<std::uint64_t>(configuration.maximum_major_landmasses) *
        sizeof(MacroContinentSummary);
    if (sample_working_bytes >
            std::numeric_limits<std::uint64_t>::max() - continent_summary_bytes ||
        sample_working_bytes + continent_summary_bytes > configuration.memory_budget_bytes)
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range,
             "Macro geography estimated working set exceeds its memory budget"});
    if (configuration.target_land_fraction_ppm == 0U ||
        configuration.target_land_fraction_ppm >= 1000000U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Target land fraction must be strictly between zero and one million ppm"});
    if (configuration.minimum_major_landmasses == 0U ||
        configuration.minimum_major_landmasses > configuration.maximum_major_landmasses ||
        configuration.maximum_major_landmasses > count)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Major landmass count range is invalid"});
    if (configuration.minimum_island_samples == 0U ||
        configuration.minimum_major_landmass_samples < configuration.minimum_island_samples ||
        configuration.minimum_major_landmass_samples > count)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Landmass area thresholds are inconsistent"});
    const auto target_land_count =
        (count * configuration.target_land_fraction_ppm + 500000U) / 1000000U;
    const auto minimum_major_area =
        configuration.minimum_major_landmasses * configuration.minimum_major_landmass_samples;
    if (target_land_count == 0U || target_land_count >= count ||
        minimum_major_area > target_land_count)
        return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                                            "Target land fraction cannot satisfy the requested "
                                            "major landmass count and minimum area"});
    if (configuration.elevation_amplitude == 0U || configuration.elevation_amplitude > 1000000000U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Elevation amplitude must be between one and one billion integer units"});
    if (configuration.mountain_threshold_ppm == 0U ||
        configuration.mountain_threshold_ppm >= 1000000U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Mountain threshold must be strictly between zero and one million ppm"});
    if (configuration.memory_budget_bytes == 0U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Macro geography memory budget must be positive"});
    return core::Result<void>::success();
}

core::Result<world::GridBounds> MacroGeography::sample_bounds(std::uint32_t column,
                                                              std::uint32_t row) const
{
    return get_sample_bounds(world_bounds, columns, rows, column, row);
}

core::Result<world::GridPosition> MacroGeography::sample_center(std::uint32_t column,
                                                                std::uint32_t row) const
{
    const auto bounds = sample_bounds(column, row);
    if (!bounds)
        return core::Result<world::GridPosition>::failure(bounds.error());
    const auto &cell = bounds.value();
    std::uint64_t width{0U}, height{0U};
    if (!axis_extent(cell.min.x, cell.max.x, width) || !axis_extent(cell.min.y, cell.max.y, height))
        return core::Result<world::GridPosition>::failure(
            {core::ErrorCode::overflow, "Macro sample dimensions cannot be represented"});
    world::GridPosition center{};
    if (!add_unsigned_offset(cell.min.x, (width - 1U) / 2U, center.x) ||
        !add_unsigned_offset(cell.min.y, (height - 1U) / 2U, center.y))
        return core::Result<world::GridPosition>::failure(
            {core::ErrorCode::overflow, "Macro sample center is out of range"});
    return core::Result<world::GridPosition>::success(center);
}

core::Result<void> MacroGeography::validate() const
{
    if (!world_id || !world_bounds.valid() || columns == 0U || rows == 0U ||
        schema_version != macro_geography_schema_version ||
        macro_configuration_schema_version != macro_geography_configuration_schema_version)
    {
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Macro geography identity, bounds, dimensions, or schema are invalid"});
    }
    std::uint64_t world_width{0U}, world_height{0U};
    if (!axis_extent(world_bounds.min.x, world_bounds.max.x, world_width) ||
        !axis_extent(world_bounds.min.y, world_bounds.max.y, world_height) ||
        columns > world_width || rows > world_height)
    {
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Macro sample lattice cannot partition the WorldBounds without empty cells"});
    }
    const auto expected = static_cast<std::uint64_t>(columns) * rows;
    if (expected != samples.size())
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Macro geography sample count does not match its dimensions"});
    if (continents.empty())
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Macro geography must contain at least one major continent summary"});
    for (std::size_t i = 0; i < continents.size(); ++i)
    {
        const auto &continent = continents[i];
        if (continent.id.value != i + 1U || continent.sample_count == 0U ||
            !continent.bounds.valid() || !world_bounds.contains_bounds(continent.bounds))
        {
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Macro continent summary identity, count, or bounds are invalid"});
        }
    }
    std::vector<std::uint64_t> continent_sample_counts(continents.size() + 1U, 0U);
    for (std::size_t i = 0; i < samples.size(); ++i)
    {
        const auto &sample = samples[i];
        if (sample.is_land)
        {
            const bool valid_landmass_kind = sample.landmass_kind == LandmassKind::major ||
                                             sample.landmass_kind == LandmassKind::island ||
                                             sample.landmass_kind == LandmassKind::fragment;
            if (sample.landmass_id == 0U || !valid_landmass_kind ||
                (sample.is_mountain != (sample.mountain_belt_id != 0U)))
            {
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Land sample has an invalid landmass or mountain-belt classification"});
            }
            if (sample.landmass_kind == LandmassKind::major)
            {
                if (!sample.continent_id || sample.continent_id.value != sample.landmass_id ||
                    sample.continent_id.value > continents.size() ||
                    continents[static_cast<std::size_t>(sample.continent_id.value - 1U)].id !=
                        sample.continent_id)
                {
                    return core::Result<void>::failure(
                        {core::ErrorCode::invalid_state,
                         "Major land sample does not reference a valid ContinentId summary"});
                }
                ++continent_sample_counts[static_cast<std::size_t>(sample.continent_id.value)];
                const auto cell_bounds = get_sample_bounds(world_bounds, columns, rows,
                                                           static_cast<std::uint32_t>(i % columns),
                                                           static_cast<std::uint32_t>(i / columns));
                if (!cell_bounds ||
                    !continents[static_cast<std::size_t>(sample.continent_id.value - 1U)]
                         .bounds.contains_bounds(cell_bounds.value()))
                {
                    return core::Result<void>::failure(
                        {core::ErrorCode::invalid_state,
                         "Continent summary envelope does not contain all of its macro samples"});
                }
            }
            else if (sample.continent_id)
            {
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Island and fragment samples must not claim a ContinentId"});
            }
            if (sample.elevation < 0)
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Land sample elevation must not be below sea level"});
            const bool valid_terminal =
                sample.drainage_terminal == DrainageTerminal::none ||
                sample.drainage_terminal == DrainageTerminal::ocean_outlet ||
                sample.drainage_terminal == DrainageTerminal::boundary_outlet ||
                sample.drainage_terminal == DrainageTerminal::closed_basin;
            if (!valid_terminal)
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Land sample has an unknown drainage terminal code"});
            if (sample.downstream_sample_index != no_downstream_sample)
            {
                if (sample.downstream_sample_index >= samples.size())
                    return core::Result<void>::failure(
                        {core::ErrorCode::out_of_range,
                         "Drainage edge points outside the macro sample field"});
                const auto target_index = sample.downstream_sample_index;
                const auto &target = samples[static_cast<std::size_t>(target_index)];
                const auto source_x = static_cast<std::uint64_t>(i % columns);
                const auto source_y = static_cast<std::uint64_t>(i / columns);
                const auto target_x = target_index % columns;
                const auto target_y = target_index / columns;
                const auto distance =
                    (source_x > target_x ? source_x - target_x : target_x - source_x) +
                    (source_y > target_y ? source_y - target_y : target_y - source_y);
                if (distance != 1U)
                    return core::Result<void>::failure(
                        {core::ErrorCode::invalid_state,
                         "Drainage edge must target a four-neighbour sample"});
                if (!target.is_land)
                {
                    if (sample.drainage_terminal != DrainageTerminal::ocean_outlet ||
                        sample.basin_id != 0U)
                        return core::Result<void>::failure(
                            {core::ErrorCode::invalid_state,
                             "Only ocean outlet edges may target sea samples"});
                }
                else
                {
                    if (sample.drainage_terminal != DrainageTerminal::none ||
                        !(target.elevation < sample.elevation ||
                          (target.elevation == sample.elevation && target_index < i)) ||
                        target.basin_id != sample.basin_id)
                    {
                        return core::Result<void>::failure({core::ErrorCode::invalid_state,
                                                            "Drainage edge must strictly decrease "
                                                            "and preserve its downstream basin"});
                    }
                }
            }
            else if (sample.drainage_terminal == DrainageTerminal::none ||
                     sample.drainage_terminal == DrainageTerminal::ocean_outlet)
            {
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Land sample is missing a valid drainage edge or terminal"});
            }
            else if ((sample.drainage_terminal == DrainageTerminal::boundary_outlet ||
                      sample.drainage_terminal == DrainageTerminal::closed_basin) &&
                     sample.basin_id == 0U)
            {
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Closed and boundary terminals require a non-zero basin ID"});
            }
        }
        else
        {
            if (sample.landmass_id != 0U || sample.continent_id || sample.mountain_belt_id != 0U ||
                sample.is_mountain || sample.elevation >= 0 ||
                sample.downstream_sample_index != no_downstream_sample ||
                sample.drainage_terminal != DrainageTerminal::none || sample.basin_id != 0U)
            {
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state, "Sea sample contains land-only data"});
            }
        }
    }
    for (std::size_t id = 1; id < continent_sample_counts.size(); ++id)
    {
        if (continent_sample_counts[id] == 0U ||
            continent_sample_counts[id] != continents[id - 1U].sample_count)
        {
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Macro continent summary sample count does not match its major landmass"});
        }
    }
    return core::Result<void>::success();
}

std::uint64_t MacroGeography::content_hash() const noexcept
{
    std::uint64_t hash = fnv_offset;
    for (const unsigned char ch : std::string_view{"ELDMGEO1"})
        hash_byte(hash, ch);
    hash_little_endian(hash, macro_geography_format_version);
    hash_little_endian(hash, schema_version);
    hash_little_endian(hash, world_bounds.min.x);
    hash_little_endian(hash, world_bounds.min.y);
    hash_little_endian(hash, world_bounds.max.x);
    hash_little_endian(hash, world_bounds.max.y);
    hash_little_endian(hash, columns);
    hash_little_endian(hash, rows);
    hash_little_endian(hash, static_cast<std::uint32_t>(continents.size()));
    hash_little_endian(hash, static_cast<std::uint64_t>(samples.size()));
    for (const auto &continent : continents)
    {
        hash_little_endian(hash, continent.id.value);
        hash_little_endian(hash, continent.sample_count);
        hash_little_endian(hash, continent.bounds.min.x);
        hash_little_endian(hash, continent.bounds.min.y);
        hash_little_endian(hash, continent.bounds.max.x);
        hash_little_endian(hash, continent.bounds.max.y);
    }
    for (const auto &sample : samples)
    {
        hash_byte(hash, sample.is_land ? 1U : 0U);
        hash_little_endian(hash, sample.landmass_id);
        hash_little_endian(hash, sample.continent_id.value);
        hash_little_endian(hash, sample.mountain_belt_id);
        hash_byte(hash, static_cast<std::uint8_t>(sample.landmass_kind));
        hash_little_endian(hash, sample.elevation);
        hash_byte(hash, sample.is_mountain ? 1U : 0U);
        hash_little_endian(hash, sample.downstream_sample_index);
        hash_byte(hash, static_cast<std::uint8_t>(sample.drainage_terminal));
        hash_little_endian(hash, sample.basin_id);
    }
    return hash;
}

std::uint64_t
MacroGeography::metadata_hash(const GenerationConfiguration &generation,
                              const MacroGeographyConfiguration &configuration) const noexcept
{
    std::uint64_t hash = fnv_offset;
    for (const unsigned char ch : std::string_view{"ELDMMETA"})
        hash_byte(hash, ch);
    hash_little_endian(hash, content_hash());
    hash_little_endian(hash, world_id.value);
    hash_little_endian(hash, generation.seed.value());
    hash_little_endian(hash, generation.configuration_schema_version);
    hash_little_endian(hash, configuration.schema_version);
    hash_string(hash, generation.generator_id);
    hash_little_endian(hash, generation.generator_version.major);
    hash_little_endian(hash, generation.generator_version.minor);
    hash_little_endian(hash, generation.generator_version.patch);
    hash_string(hash, GenerationSeed::derivation_version);
    hash_little_endian(hash, configuration.columns);
    hash_little_endian(hash, configuration.rows);
    hash_little_endian(hash, configuration.target_land_fraction_ppm);
    hash_little_endian(hash, configuration.minimum_major_landmasses);
    hash_little_endian(hash, configuration.maximum_major_landmasses);
    hash_little_endian(hash, configuration.minimum_major_landmass_samples);
    hash_little_endian(hash, configuration.minimum_island_samples);
    hash_little_endian(hash, configuration.elevation_amplitude);
    hash_little_endian(hash, configuration.mountain_threshold_ppm);
    hash_little_endian(hash, configuration.memory_budget_bytes);
    hash_byte(hash, configuration.boundary_outlets_enabled ? 1U : 0U);
    return hash;
}

core::Result<MacroGeography>
generate_macro_geography(const GenerationConfiguration &generation,
                         const MacroGeographyConfiguration &configuration)
{
    static constexpr std::array<std::string_view, 0> no_dependencies{};
    static constexpr std::array<std::string_view, 1> input_dependency{"InputValidation"};
    static constexpr std::array<std::string_view, 1> domain_dependency{"MacroDomainPartition"};
    static constexpr std::array<std::string_view, 1> landsea_dependency{"LandSeaField"};
    static constexpr std::array<std::string_view, 1> landmass_dependency{"LandmassClassification"};
    static constexpr std::array<std::string_view, 1> relief_dependency{"MacroReliefField"};
    static constexpr std::array<std::string_view, 1> mountain_dependency{"MountainBelts"};
    static constexpr std::array<std::string_view, 1> drainage_dependency{"DrainageAndBasins"};
    static constexpr std::array<std::string_view, 1> validation_dependency{"GeographyValidation"};
    const std::array<MacroStage, 9> stages{
        MacroStage{"InputValidation", no_dependencies, generation, configuration},
        MacroStage{"MacroDomainPartition", input_dependency, generation, configuration},
        MacroStage{"LandSeaField", domain_dependency, generation, configuration},
        MacroStage{"LandmassClassification", landsea_dependency, generation, configuration},
        MacroStage{"MacroReliefField", landmass_dependency, generation, configuration},
        MacroStage{"MountainBelts", relief_dependency, generation, configuration},
        MacroStage{"DrainageAndBasins", mountain_dependency, generation, configuration},
        MacroStage{"GeographyValidation", drainage_dependency, generation, configuration},
        MacroStage{"MacroGeographyAssembly", validation_dependency, generation, configuration}};
    std::array<const GenerationStage *, 9> stage_refs{};
    for (std::size_t i = 0; i < stages.size(); ++i)
        stage_refs[i] = &stages[i];
    const GenerationGraph graph;
    try
    {
        GenerationContext context{generation};
        const auto report = graph.execute(stage_refs, context);
        if (!report)
            return core::Result<MacroGeography>::failure(report.error());
        const auto output = context.output<std::shared_ptr<MacroGeography>>("macro_geography");
        if (!output)
            return core::Result<MacroGeography>::failure(output.error());
        auto artifact = output.value().get();
        return core::Result<MacroGeography>::success(std::move(*artifact));
    }
    catch (const std::bad_alloc &)
    {
        return core::Result<MacroGeography>::failure(
            {core::ErrorCode::out_of_range,
             "Macro geography generation could not satisfy its working-memory allocation"});
    }
}

} // namespace eldoria::generation
