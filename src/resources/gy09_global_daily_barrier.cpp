#include "eldoria/resources/gy09_global_daily_barrier.hpp"

#include "eldoria/simulation/ecology_simulation.hpp"

#include <limits>
#include <type_traits>
#include <utility>

namespace eldoria::resources
{

core::Result<void> advance_gy09_global_daily_barrier(
    ecology::EcologyState &ecology_state, NaturalResourceWorld &resource_world,
    const ecology::SpeciesCatalog &species_catalog,
    const generation::MacroGeography &geography,
    const generation::ClimateBiomes &climate,
    const simulation::WorldCalendar &calendar, std::uint64_t ticks_per_day,
    std::uint64_t target_world_tick, Gy09ResourceDailyDeltaProvider resource_provider)
{
    static_assert(std::is_nothrow_swappable_v<ecology::EcologyState>);
    static_assert(std::is_nothrow_swappable_v<NaturalResourceWorld>);

    if (ticks_per_day == 0 || ticks_per_day != calendar.ticks_per_day() ||
        target_world_tick % ticks_per_day != 0)
    {
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Global daily barrier requires a calendar-aligned WorldTick"});
    }

    const auto target_day = target_world_tick / ticks_per_day;
    if (ecology_state.last_processed_day != resource_world.last_processed_day)
    {
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "GY-07 and GY-08 daily cursors disagree before the global barrier"});
    }
    if (target_day <= ecology_state.last_processed_day)
    {
        return core::Result<void>::success();
    }

    auto staged_ecology = ecology_state;
    auto staged_resources = resource_world;
    auto day = staged_ecology.last_processed_day;
    while (day < target_day)
    {
        if (day == std::numeric_limits<std::uint64_t>::max())
        {
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Global daily barrier day counter overflow"});
        }
        ++day;
        if (day - 1U > std::numeric_limits<std::uint64_t>::max() / ticks_per_day)
        {
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Global daily barrier calendar tick overflow"});
        }

        const auto day_start_tick = (day - 1U) * ticks_per_day;
        simulation::WorldSeason season;
        try
        {
            season = calendar.date_at(day_start_tick).season;
        }
        catch (const std::exception &error)
        {
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state, error.what()});
        }

        const auto ecology_result = simulation::advance_ecology_day(
            staged_ecology, species_catalog, geography, climate, day, season);
        if (!ecology_result)
        {
            return ecology_result;
        }

        core::Result<std::vector<ResourceDailyDelta>> deltas =
            resource_provider
                ? resource_provider(staged_resources, day, season)
                : calculate_resource_daily_deltas(staged_resources, geography, climate, season);
        if (!deltas)
        {
            return core::Result<void>::failure(deltas.error());
        }

        const auto resource_result =
            apply_resource_daily_cycle(staged_resources, deltas.value(), day);
        if (!resource_result)
        {
            return core::Result<void>::failure(resource_result.error());
        }
    }

    using std::swap;
    swap(ecology_state, staged_ecology);
    swap(resource_world, staged_resources);
    return core::Result<void>::success();
}

core::Result<void> register_gy09_global_daily_barrier(
    simulation::SimulationPipeline &pipeline, ecology::EcologyState &ecology_state,
    NaturalResourceWorld &resource_world, const ecology::SpeciesCatalog &species_catalog,
    const generation::MacroGeography &geography,
    const generation::ClimateBiomes &climate, simulation::WorldCalendar calendar,
    std::uint64_t ticks_per_day, Gy09ResourceDailyDeltaProvider resource_provider)
{
    if (ticks_per_day == 0 || ticks_per_day != calendar.ticks_per_day())
    {
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Global barrier ticks/day do not match calendar"});
    }

    const auto existing = pipeline.registered_system_order();
    for (const auto &system : existing)
    {
        if (system.id == "eldoria.ecology.daily" ||
            system.id == "eldoria.resources.daily-cycle" ||
            system.id == "eldoria.gy09.global-daily-barrier")
        {
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "GY-07/GY-08 daily systems must be registered through one global barrier"});
        }
    }

    try
    {
        pipeline.register_system(
            {"eldoria.gy09.global-daily-barrier",
             simulation::TickPhase::world_state_transitions, 0},
            [&ecology_state, &resource_world, &species_catalog, &geography, &climate,
             calendar = std::move(calendar), ticks_per_day,
             resource_provider = std::move(resource_provider)](
                const simulation::TickContext &context)
            {
                if (context.target_tick == 0 || context.target_tick % ticks_per_day != 0)
                {
                    return simulation::PipelineOperationResult::success();
                }
                const auto result = advance_gy09_global_daily_barrier(
                    ecology_state, resource_world, species_catalog, geography, climate,
                    calendar, ticks_per_day, context.target_tick, resource_provider);
                return result ? simulation::PipelineOperationResult::success()
                              : simulation::PipelineOperationResult::failure(result.error().message);
            });
    }
    catch (const std::exception &error)
    {
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state, error.what()});
    }
    return core::Result<void>::success();
}

} // namespace eldoria::resources
