#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/ecology/ecology_state.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/world_calendar.hpp"
namespace eldoria::simulation
{
[[nodiscard]] core::Result<void>
advance_ecology_day(ecology::EcologyState &, const ecology::SpeciesCatalog &,
                    const generation::MacroGeography &, const generation::ClimateBiomes &,
                    std::uint64_t completed_world_day, WorldSeason season);
[[nodiscard]] core::Result<void>
register_ecology_daily_system(SimulationPipeline &, ecology::EcologyState &,
                              const ecology::SpeciesCatalog &, const generation::MacroGeography &,
                              const generation::ClimateBiomes &, const WorldCalendar &,
                              std::uint64_t ticks_per_day);
} // namespace eldoria::simulation
