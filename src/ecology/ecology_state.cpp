#include "eldoria/ecology/ecology_state.hpp"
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
} // namespace
core::Result<void> validate_ecology_state(const EcologyState &s)
{
    if (s.schema_version != ecology_state_schema_version || s.macro_columns == 0U ||
        s.macro_rows == 0U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state, "Ecology schema or macro dimensions invalid"});
    const auto cells = static_cast<std::uint64_t>(s.macro_columns) * s.macro_rows;
    if (cells / static_cast<std::uint64_t>(s.macro_columns) != s.macro_rows)
        return core::Result<void>::failure(
            {core::ErrorCode::overflow, "Macro sample count overflow"});
    if (s.season_index > 3U || s.daily_accumulator_ticks >= 5'184'000ULL ||
        s.seasonal_accumulator_ticks >= 5'184'000ULL)
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range, "Ecology calendar/remainder fields invalid"});
    for (const auto &h : s.suitability)
        if (h.sample_index >= cells || h.species_id == 0U || h.score_ppm > ecology_scale)
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Habitat suitability record invalid"});
    for (const auto &p : s.plants)
        if (p.sample_index >= cells || !p.species_id || p.density_ppm > ecology_scale ||
            p.cover_ppm > ecology_scale || p.stress_ppm > ecology_scale)
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Plant community invariant violated"});
    for (const auto &p : s.populations)
        if (!p.id || p.sample_index >= cells || !p.species_id || p.count > p.carrying_capacity)
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Animal population invariant violated"});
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
    add(h, s.suitability.size());
    for (const auto &x : s.suitability)
    {
        add(h, x.sample_index);
        add(h, static_cast<std::uint8_t>(x.kind));
        add(h, x.species_id);
        add(h, static_cast<std::uint8_t>(x.classification));
        add(h, x.score_ppm);
    }
    add(h, s.plants.size());
    for (const auto &x : s.plants)
    {
        add(h, x.sample_index);
        add(h, x.species_id.value);
        add(h, x.density_ppm);
        add(h, x.cover_ppm);
        add(h, x.biomass);
        add(h, x.growth_remainder);
        add(h, x.spread_remainder);
        add(h, x.stress_ppm);
    }
    add(h, s.populations.size());
    for (const auto &x : s.populations)
    {
        add(h, x.id.value);
        add(h, x.sample_index);
        add(h, x.species_id.value);
        add(h, x.count);
        add(h, x.carrying_capacity);
        add(h, x.food_demand_remainder);
        add(h, x.reproduction_remainder);
        add(h, x.mortality_remainder);
        add(h, x.spread_remainder);
    }
    return h;
}
} // namespace eldoria::ecology
