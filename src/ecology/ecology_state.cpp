#include "eldoria/ecology/ecology_state.hpp"
#include <limits>
#include <tuple>
namespace eldoria::ecology
{
namespace
{
void add(std::uint64_t &h, std::uint64_t v) noexcept
{
    for (unsigned s = 0; s < 64U; s += 8U)
    {
        h ^= (v >> s) & 0xffU;
        h *= 1099511628211ULL;
    }
}
SuitabilityClass classify(std::uint32_t score) noexcept
{
    if (score < 200000U)
        return SuitabilityClass::unsuitable;
    if (score < 450000U)
        return SuitabilityClass::marginal;
    if (score < 750000U)
        return SuitabilityClass::suitable;
    return SuitabilityClass::optimal;
}
bool valid_habitat(const HabitatSuitability &h) noexcept
{
    return h.score_ppm <= ecology_scale &&
           static_cast<std::uint8_t>(h.classification) <=
               static_cast<std::uint8_t>(SuitabilityClass::optimal) &&
           h.classification == classify(h.score_ppm);
}
} // namespace
core::Result<void> validate_ecology_state(const EcologyState &s)
{
    if (s.schema_version != ecology_state_schema_version || s.macro_columns == 0U ||
        s.macro_rows == 0U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state, "Ecology schema or macro dimensions invalid"});
    const auto cells = static_cast<std::uint64_t>(s.macro_columns) * s.macro_rows;
    if (cells / static_cast<std::uint64_t>(s.macro_columns) != s.macro_rows ||
        cells > static_cast<std::uint64_t>(std::numeric_limits<MacroSampleIndex>::max()) + 1ULL)
        return core::Result<void>::failure(
            {core::ErrorCode::overflow, "Macro sample count exceeds Ecology index range"});
    if (s.season_index > 3U || s.daily_accumulator_ticks >= 5184000ULL ||
        s.seasonal_accumulator_ticks >= 5184000ULL)
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range, "Ecology calendar/remainder fields invalid"});
    for (std::size_t i = 0; i < s.plants.size(); ++i)
    {
        const auto &p = s.plants[i];
        if (p.sample_index >= cells || !p.species_id || p.density_ppm > ecology_scale ||
            p.cover_ppm > ecology_scale || p.stress_ppm > ecology_scale ||
            p.growth_remainder >= ecology_scale || p.spread_remainder >= ecology_scale ||
            !valid_habitat(p.habitat))
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Plant community invariant violated"});
        if (i > 0U)
        {
            const auto &prev = s.plants[i - 1U];
            if (!(std::tuple{prev.sample_index, prev.species_id.value} <
                  std::tuple{p.sample_index, p.species_id.value}))
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Plant communities must be canonical and unique"});
        }
    }
    for (std::size_t i = 0; i < s.populations.size(); ++i)
    {
        const auto &p = s.populations[i];
        if (!p.id || p.sample_index >= cells || !p.species_id || p.count > p.carrying_capacity ||
            p.reproduction_remainder >= ecology_scale || p.mortality_remainder >= ecology_scale ||
            p.spread_remainder >= ecology_scale || p.food_demand_remainder >= ecology_scale ||
            !valid_habitat(p.habitat))
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Animal population invariant violated"});
        if (i > 0U && s.populations[i - 1U].id.value >= p.id.value)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Populations must be sorted by unique stable PopulationId"});
    }
    return core::Result<void>::success();
}
std::uint64_t ecology_state_hash(const EcologyState &s) noexcept
{
    std::uint64_t h = 14695981039346656037ULL;
    add(h, s.schema_version);
    add(h, s.macro_columns);
    add(h, s.macro_rows);
    add(h, s.last_processed_day);
    add(h, s.last_season_transition_day);
    add(h, s.season_index);
    add(h, s.daily_accumulator_ticks);
    add(h, s.seasonal_accumulator_ticks);
    add(h, s.plants.size());
    for (const auto &p : s.plants)
    {
        add(h, p.sample_index);
        add(h, p.species_id.value);
        add(h, p.density_ppm);
        add(h, p.cover_ppm);
        add(h, p.biomass);
        add(h, p.growth_remainder);
        add(h, p.spread_remainder);
        add(h, p.stress_ppm);
        add(h, static_cast<std::uint8_t>(p.habitat.classification));
        add(h, p.habitat.score_ppm);
    }
    add(h, s.populations.size());
    for (const auto &p : s.populations)
    {
        add(h, p.id.value);
        add(h, p.sample_index);
        add(h, p.species_id.value);
        add(h, p.count);
        add(h, p.carrying_capacity);
        add(h, p.food_demand_remainder);
        add(h, p.reproduction_remainder);
        add(h, p.mortality_remainder);
        add(h, p.spread_remainder);
        add(h, static_cast<std::uint8_t>(p.habitat.classification));
        add(h, p.habitat.score_ppm);
    }
    return h;
}
} // namespace eldoria::ecology
