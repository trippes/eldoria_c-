#include "eldoria/simulation/time_skip_controller.hpp"

#include "eldoria/core/time/world_tick.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace eldoria::simulation
{

TimeSkipRequest make_time_skip_request(
    core::time::WorldTick expected_start_tick,
    std::uint64_t amount,
    TimeSkipUnit unit,
    std::string requester_id)
{
    if (amount == 0)
    {
        throw std::invalid_argument{"A time-skip duration must be greater than zero"};
    }

    core::time::WorldTick ticks_per_unit{0};
    switch (unit)
    {
    case TimeSkipUnit::seconds:
        ticks_per_unit = 60;
        break;
    case TimeSkipUnit::minutes:
        ticks_per_unit = 3'600;
        break;
    case TimeSkipUnit::hours:
        ticks_per_unit = 216'000;
        break;
    default:
        throw std::invalid_argument{"Unknown time-skip duration unit"};
    }

    core::time::WorldTick duration_ticks{0};
    if (!core::time::try_multiply(amount, ticks_per_unit, duration_ticks))
    {
        throw std::overflow_error{"Time-skip duration exceeds the WorldTick range"};
    }

    return TimeSkipRequest{
        expected_start_tick,
        duration_ticks,
        std::move(requester_id)
    };
}

TimeSkipController::TimeSkipController(
    SimulationRuntime& runtime,
    const ScheduledEventPipeline& scheduled_pipeline)
    : runtime_{runtime}
    , scheduled_pipeline_{scheduled_pipeline}
{
    if (runtime_.pipeline_ != &scheduled_pipeline_)
    {
        throw std::invalid_argument{
            "TimeSkipController and SimulationRuntime must share one pipeline"};
    }
}

TimeSkipResult TimeSkipController::execute(
    const TimeSkipRequest& request,
    CancellationProbe cancellation_probe)
{
    const auto current_tick = runtime_.world_clock_.now();
    TimeSkipResult result{
        TimeSkipStatus::failed,
        current_tick,
        current_tick,
        current_tick,
        0,
        {}
    };

    core::time::WorldTick target_tick{0};
    try
    {
        if (runtime_.is_faulted())
        {
            throw std::logic_error{"Cannot time-skip a fail-stopped SimulationRuntime"};
        }
        if (runtime_.is_paused())
        {
            throw std::logic_error{"Cannot time-skip while SimulationRuntime is paused"};
        }
        // Close the real-time interval at the request boundary before
        // deciding whether carry is clear. The final baseline reset excludes
        // only time spent executing the skip, not time elapsed before the request.
        if (runtime_.monotonic_clock_ != nullptr)
        {
            static_cast<void>(runtime_.accumulate_from_monotonic_clock());
        }
        if (runtime_.pending_ticks() != 0)
        {
            throw std::logic_error{
                "Real-time carry ticks must be drained before a time skip"};
        }
        if (request.duration_ticks == 0)
        {
            throw std::invalid_argument{"A time-skip duration must be greater than zero"};
        }
        if (!core::time::try_add(
                request.expected_start_tick, request.duration_ticks, target_tick))
        {
            throw std::overflow_error{"Time-skip target WorldTick overflow"};
        }
        result.target_tick = target_tick;
        if (request.expected_start_tick != current_tick)
        {
            throw std::logic_error{"Time-skip request has a stale starting WorldTick"};
        }
        if (target_tick <= current_tick)
        {
            throw std::invalid_argument{"Time-skip target must be later than the current tick"};
        }
    }
    catch (const std::exception& exception)
    {
        result.status = TimeSkipStatus::failed;
        result.last_successful_tick = runtime_.world_clock_.now();
        result.message = exception.what();
        return result;
    }
    catch (...)
    {
        result.status = TimeSkipStatus::failed;
        result.last_successful_tick = runtime_.world_clock_.now();
        result.message = "Unknown time-skip validation failure";
        return result;
    }

    // The request-boundary sample above has already established the baseline.
    // Only the end sample is needed to exclude the time spent executing the skip.
    bool stopped_early = false;
    try
    {
        while (runtime_.world_clock_.now() < target_tick && !stopped_early)
        {
            auto segment_end = target_tick;
            const auto next_event_tick = scheduled_pipeline_.next_scheduled_tick();
            if (next_event_tick)
            {
                const auto now = runtime_.world_clock_.now();
                if (*next_event_tick <= now)
                {
                    segment_end = std::min(target_tick, now + 1);
                }
                else if (*next_event_tick < segment_end)
                {
                    segment_end = *next_event_tick;
                }
            }

            bool segment_started = false;
            while (runtime_.world_clock_.now() < segment_end)
            {
                if (cancellation_probe && cancellation_probe())
                {
                    result.status = TimeSkipStatus::cancelled;
                    result.last_successful_tick = runtime_.world_clock_.now();
                    result.message = "Time skip cancelled at a committed tick boundary";
                    stopped_early = true;
                    break;
                }

                const auto previous_tick = runtime_.world_clock_.now();
                static_cast<void>(runtime_.execute_time_skip_tick(previous_tick));
                const auto committed_tick = runtime_.world_clock_.now();
                result.last_successful_tick = committed_tick;
                if (!segment_started)
                {
                    ++result.segments_processed;
                    segment_started = true;
                }

                if (scheduled_pipeline_.critical_event_seen_this_tick())
                {
                    result.status = TimeSkipStatus::interrupted_by_critical_event;
                    result.message = "A critical scheduled event was committed";
                    stopped_early = true;
                    break;
                }

                // A handler or simulation system may insert an earlier future
                // event while this segment is running. Re-evaluate the boundary.
                const auto newly_scheduled_tick =
                    scheduled_pipeline_.next_scheduled_tick();
                if (newly_scheduled_tick
                    && *newly_scheduled_tick > committed_tick
                    && *newly_scheduled_tick < segment_end)
                {
                    segment_end = *newly_scheduled_tick;
                }
            }
        }

        if (!stopped_early)
        {
            result.status = TimeSkipStatus::completed;
            result.last_successful_tick = runtime_.world_clock_.now();
            result.message = "Requested target tick reached";
        }
    }
    catch (const std::exception& exception)
    {
        result.status = TimeSkipStatus::failed;
        result.last_successful_tick = runtime_.world_clock_.now();
        result.message = exception.what();
    }
    catch (...)
    {
        result.status = TimeSkipStatus::failed;
        result.last_successful_tick = runtime_.world_clock_.now();
        result.message = "Unknown time-skip failure";
    }

    runtime_.reset_monotonic_baseline();
    return result;
}

} // namespace eldoria::simulation
