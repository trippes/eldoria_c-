#include "eldoria/simulation/simulation_runtime.hpp"

#include "eldoria/core/time/world_tick.hpp"

#include <limits>
#include <stdexcept>

namespace eldoria::simulation
{

SimulationRuntime::SimulationRuntime(WorldClock& world_clock) noexcept
    : world_clock_{world_clock}
    , pipeline_{&default_pipeline_}
{
}

SimulationRuntime::SimulationRuntime(
    WorldClock& world_clock,
    core::time::MonotonicClock& monotonic_clock) noexcept
    : world_clock_{world_clock}
    , pipeline_{&default_pipeline_}
    , monotonic_clock_{&monotonic_clock}
{
}

SimulationRuntime::SimulationRuntime(
    WorldClock& world_clock,
    SimulationPipeline& pipeline) noexcept
    : world_clock_{world_clock}
    , pipeline_{&pipeline}
{
}

SimulationRuntime::SimulationRuntime(
    WorldClock& world_clock,
    SimulationPipeline& pipeline,
    core::time::MonotonicClock& monotonic_clock) noexcept
    : world_clock_{world_clock}
    , pipeline_{&pipeline}
    , monotonic_clock_{&monotonic_clock}
{
}

core::time::WorldTick SimulationRuntime::accumulate_elapsed(
    std::chrono::nanoseconds elapsed)
{
    if (faulted_)
    {
        throw std::logic_error{
            "SimulationRuntime is fail-stopped: " + fault_message_};
    }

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

core::time::WorldTick SimulationRuntime::accumulate_from_monotonic_clock()
{
    if (faulted_)
    {
        throw std::logic_error{
            "SimulationRuntime is fail-stopped: " + fault_message_};
    }

    if (monotonic_clock_ == nullptr)
    {
        throw std::logic_error{"No monotonic clock is attached to SimulationRuntime"};
    }

    const auto current_sample = monotonic_clock_->now_nanoseconds();

    if (!has_monotonic_sample_)
    {
        last_monotonic_sample_ = current_sample;
        has_monotonic_sample_ = true;
        return 0;
    }

    if (current_sample < last_monotonic_sample_)
    {
        throw std::logic_error{"Monotonic clock moved backwards"};
    }

    const auto elapsed_ns = current_sample - last_monotonic_sample_;
    constexpr auto max_duration =
        static_cast<std::uint64_t>(
            std::numeric_limits<std::chrono::nanoseconds::rep>::max());

    if (elapsed_ns > max_duration)
    {
        throw std::overflow_error{"Measured elapsed time exceeds nanoseconds range"};
    }

    const auto produced_ticks = accumulate_elapsed(
        std::chrono::nanoseconds{
            static_cast<std::chrono::nanoseconds::rep>(elapsed_ns)});

    last_monotonic_sample_ = current_sample;
    return produced_ticks;
}

bool SimulationRuntime::step_one_tick()
{
    if (faulted_)
    {
        throw std::logic_error{
            "SimulationRuntime is fail-stopped: " + fault_message_};
    }

    if (paused_ || pending_ticks_ == 0)
    {
        return false;
    }

    const auto current_tick = world_clock_.now();
    if (current_tick == std::numeric_limits<core::time::WorldTick>::max())
    {
        throw std::overflow_error{"WorldClock tick counter overflow"};
    }

    const TickContext context{
        current_tick,
        current_tick + 1,
        SimulationStep{1}
    };

    const auto result = pipeline_->execute_tick(context);
    if (result.status == TickExecutionStatus::phase_failed)
    {
        throw std::runtime_error{
            "Simulation tick evaluation failed: " + result.message};
    }

    if (result.status == TickExecutionStatus::commit_failed)
    {
        faulted_ = true;
        fault_message_ = result.message;
        throw std::runtime_error{
            "Simulation tick commit failed; runtime entered fail-stop state: "
            + fault_message_};
    }

    world_clock_.advance_to(context.target_tick);
    --pending_ticks_;
    return true;
}

core::time::WorldTick SimulationRuntime::pending_ticks() const noexcept
{
    return pending_ticks_;
}

void SimulationRuntime::set_paused(bool paused)
{
    if (paused_ == paused)
    {
        return;
    }

    if (monotonic_clock_ != nullptr)
    {
        if (!paused_ && has_monotonic_sample_)
        {
            // Account for the final running interval; this also updates baseline.
            static_cast<void>(accumulate_from_monotonic_clock());
        }
        else
        {
            // On first pause or resume, establish a baseline without accumulation.
            last_monotonic_sample_ = monotonic_clock_->now_nanoseconds();
            has_monotonic_sample_ = true;
        }
    }

    paused_ = paused;
}

bool SimulationRuntime::is_paused() const noexcept
{
    return paused_;
}

bool SimulationRuntime::is_faulted() const noexcept
{
    return faulted_;
}

const std::string& SimulationRuntime::fault_message() const noexcept
{
    return fault_message_;
}

} // namespace eldoria::simulation
