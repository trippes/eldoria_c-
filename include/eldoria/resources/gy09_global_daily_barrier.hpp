#pragma once

#include "eldoria/ecology/ecology_state.hpp"
#include "eldoria/ecology/species_catalog.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/resources/natural_resources.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/world_calendar.hpp"

#include <functional>
#include <vector>

namespace eldoria::resources
{

using Gy09ResourceDailyDeltaProvider =
    std::function<core::Result<std::vector<ResourceDailyDelta>>(
        const NaturalResourceWorld &, std::uint64_t, simulation::WorldSeason)>;

/// Advances GY-07 ecology and GY-08 resources as one exact, day-ordered global
/// barrier. Both authoritative states are staged and published together.
[[nodiscard]] core::Result<void> advance_gy09_global_daily_barrier(
    ecology::EcologyState &ecology_state, NaturalResourceWorld &resource_world,
    const ecology::SpeciesCatalog &species_catalog,
    const generation::MacroGeography &geography,
    const generation::ClimateBiomes &climate,
    const simulation::WorldCalendar &calendar, std::uint64_t ticks_per_day,
    std::uint64_t target_world_tick, Gy09ResourceDailyDeltaProvider resource_provider = {});

/// Register this combined system instead of separately registering the GY-07
/// and GY-08 daily systems. The helper rejects an already split registration.
[[nodiscard]] core::Result<void> register_gy09_global_daily_barrier(
    simulation::SimulationPipeline &pipeline, ecology::EcologyState &ecology_state,
    NaturalResourceWorld &resource_world, const ecology::SpeciesCatalog &species_catalog,
    const generation::MacroGeography &geography,
    const generation::ClimateBiomes &climate, simulation::WorldCalendar calendar,
    std::uint64_t ticks_per_day, Gy09ResourceDailyDeltaProvider resource_provider = {});

} // namespace eldoria::resources
