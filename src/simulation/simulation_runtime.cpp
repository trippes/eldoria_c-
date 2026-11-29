#include "eldoria/simulation/simulation_runtime.hpp"

#include "eldoria/core/time/world_tick.hpp"

#include <limits>
#include <stdexcept>

namespace eldoria::simulation
{

SimulationRuntime::SimulationRuntime(core::time::WorldClock& world_clock) noexcept
    : world_clock_{world_clock}
{
}

core::time::WorldTick SimulationRuntime::accumulate_elapsed(
    std::chrono::nanoseconds elapsed)
{
    if (elapsed.count() < 0)
    {
        throw std::invalid_argument{"Elapsed simulation time cannot be negative"};
    }

    if (paused_ || elapsed.count() == 0)
    {
        return 0;
    }

    const auto elapsed_ns = static_cast<std::uint64_t>(elapsed.count());
    const auto whole_seconds = elapsed_ns / nanoseconds_per_second;
    const auto remaining_ns = elapsed_ns % nanoseconds_per_second;

    constexpr auto tick_rate = core::time::ticks_per_real_second;
    constexpr auto max_tick = std::numeric_limits<core::time::WorldTick>::max();

    if (whole_seconds > max_tick / tick_rate)
    {
        throw std::overflow_error{"Elapsed time exceeds the WorldTick range"};
    }

    const auto whole_ticks = whole_seconds * tick_rate;
    const auto fractional_numerator =
        remaining_ns * tick_rate + fractional_tick_numerator_;
    const auto fractional_ticks = fractional_numerator / nanoseconds_per_second;
    const auto next_fractional_numerator =
        fractional_numerator % nanoseconds_per_second;

    if (fractional_ticks > max_tick - whole_ticks)
    {
        throw std::overflow_error{"Elapsed time exceeds the WorldTick range"};
    }

    const auto newly_available_ticks = whole_ticks + fractional_ticks;

    if (newly_available_ticks > max_tick - pending_ticks_)
    {
        throw std::overflow_error{"Pending simulation tick counter overflow"};
    }

    // Commit only after all arithmetic and range checks have succeeded.
    pending_ticks_ += newly_available_ticks;
    fractional_tick_numerator_ = next_fractional_numerator;

    return newly_available_ticks;
}

bool SimulationRuntime::step_one_tick()
{
    if (paused_ || pending_ticks_ == 0)
    {
        return false;
    }

    const auto current_tick = world_clock_.now();
    if (current_tick == std::numeric_limits<core::time::WorldTick>::max())
    {
        throw std::overflow_error{"WorldClock tick counter overflow"};
    }

    world_clock_.advance_to(current_tick + 1);
    --pending_ticks_;

    return true;
}

core::time::WorldTick SimulationRuntime::pending_ticks() const noexcept
{
    return pending_ticks_;
}

void SimulationRuntime::set_paused(bool paused) noexcept
{
    paused_ = paused;
}

bool SimulationRuntime::is_paused() const noexcept
{
    return paused_;
}

} // namespace eldoria::simulation
