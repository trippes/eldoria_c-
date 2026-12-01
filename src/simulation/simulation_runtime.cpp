#include "eldoria/simulation/simulation_runtime.hpp"

#include <stdexcept>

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
    SimulationPipeline& pipeline)
    : world_clock_{world_clock}
    , pipeline_{&pipeline}
{
    if (pipeline.world_clock_binding() != nullptr
        && pipeline.world_clock_binding() != &world_clock_)
        throw std::invalid_argument{"SimulationPipeline is bound to a different WorldInstance clock"};
}

SimulationRuntime::SimulationRuntime(
    WorldClock& world_clock,
    SimulationPipeline& pipeline,
    core::time::MonotonicClock& monotonic_clock)
    : world_clock_{world_clock}
    , pipeline_{&pipeline}
    , monotonic_clock_{&monotonic_clock}
{
    if (pipeline.world_clock_binding() != nullptr
        && pipeline.world_clock_binding() != &world_clock_)
        throw std::invalid_argument{"SimulationPipeline is bound to a different WorldInstance clock"};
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
    core::time::WorldTick whole_ticks{0};

    if (!core::time::try_multiply(whole_seconds, tick_rate, whole_ticks))
    {
        throw std::overflow_error{"Elapsed time exceeds the WorldTick range"};
    }
    const auto fractional_numerator =
        remaining_ns * tick_rate + fractional_tick_numerator_;
    const auto fractional_ticks = fractional_numerator / nanoseconds_per_second;
    const auto next_fractional_numerator =
        fractional_numerator % nanoseconds_per_second;

    core::time::WorldTick newly_available_ticks{0};
    if (!core::time::try_add(whole_ticks, fractional_ticks, newly_available_ticks))
    {
        throw std::overflow_error{"Elapsed time exceeds the WorldTick range"};
    }

    core::time::WorldTick next_pending_ticks{0};
    if (!core::time::try_add(pending_ticks_, newly_available_ticks, next_pending_ticks))
    {
        throw std::overflow_error{"Pending simulation tick counter overflow"};
    }

    // Commit only after all arithmetic and range checks have succeeded.
    pending_ticks_ = next_pending_ticks;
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

    return execute_tick(true, world_clock_.now());
}

void SimulationRuntime::reset_monotonic_baseline() noexcept
{
    if (monotonic_clock_ == nullptr)
    {
        return;
    }

    const auto sample = monotonic_clock_->now_nanoseconds();
    if (!has_monotonic_sample_ || sample >= last_monotonic_sample_)
    {
        last_monotonic_sample_ = sample;
        has_monotonic_sample_ = true;
    }
}

bool SimulationRuntime::execute_time_skip_tick(
    core::time::WorldTick expected_previous_tick)
{
    if (faulted_)
    {
        throw std::logic_error{
            "SimulationRuntime is fail-stopped: " + fault_message_};
    }
    if (paused_)
    {
        throw std::logic_error{"A paused SimulationRuntime cannot execute a time-skip tick"};
    }
    if (pending_ticks_ != 0)
    {
        throw std::logic_error{
            "Real-time carry ticks must be drained before a time skip"};
    }

    return execute_tick(false, expected_previous_tick);
}

bool SimulationRuntime::execute_tick(
    bool consume_pending_tick,
    core::time::WorldTick expected_previous_tick)
{
    const auto current_tick = world_clock_.now();
    if (current_tick != expected_previous_tick)
    {
        throw std::logic_error{"SimulationRuntime tick precondition is stale"};
    }
    if (current_tick == std::numeric_limits<core::time::WorldTick>::max())
    {
        throw std::overflow_error{"WorldClock tick counter overflow"};
    }

    core::time::WorldTick target_tick{0};
    if (!core::time::try_add(current_tick, 1, target_tick))
    {
        throw std::overflow_error{"WorldClock tick counter overflow"};
    }

    const TickContext context{
        current_tick,
        target_tick,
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

    core::time::WorldTick remaining_pending_ticks = pending_ticks_;
    if (consume_pending_tick
        && !core::time::try_subtract(pending_ticks_, 1, remaining_pending_ticks))
    {
        throw std::logic_error{"Pending simulation tick invariant violated"};
    }

    world_clock_.advance_to(context.target_tick);
    if (consume_pending_tick)
    {
        pending_ticks_ = remaining_pending_ticks;
    }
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

SimulationRuntimeState SimulationRuntime::snapshot_state() const
{
    return {pending_ticks_, fractional_tick_numerator_, paused_, faulted_, fault_message_};
}

void SimulationRuntime::restore_state(const SimulationRuntimeState& state)
{
    if (state.fractional_tick_numerator >= nanoseconds_per_second)
        throw std::invalid_argument{"Invalid fractional tick numerator"};
    if (state.faulted == state.fault_message.empty())
        throw std::invalid_argument{"Inconsistent runtime fault continuation state"};
    if (faulted_ && !state.faulted)
        throw std::logic_error{"A faulted runtime cannot be restored to a healthy state"};

    pending_ticks_ = state.pending_ticks;
    fractional_tick_numerator_ = state.fractional_tick_numerator;
    paused_ = state.paused;
    faulted_ = state.faulted;
    fault_message_ = state.fault_message;
    has_monotonic_sample_ = false;
    last_monotonic_sample_ = 0;
    if (monotonic_clock_ != nullptr)
    {
        last_monotonic_sample_ = monotonic_clock_->now_nanoseconds();
        has_monotonic_sample_ = true;
    }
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
