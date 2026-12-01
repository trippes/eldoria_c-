#pragma once

#include "eldoria/core/time/world_tick.hpp"
#include "eldoria/simulation/scheduled_event_pipeline.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"

#include <cstdint>
#include <functional>
#include <string>

namespace eldoria::simulation
{

enum class TimeSkipUnit : std::uint8_t
{
    seconds,
    minutes,
    hours
};

/// A duration-based request anchored to the caller's observed tick; execution validates it.
struct TimeSkipRequest final
{
    core::time::WorldTick expected_start_tick{0};
    core::time::WorldTick duration_ticks{0};
    std::string requester_id;
};

[[nodiscard]] TimeSkipRequest make_time_skip_request(
    core::time::WorldTick expected_start_tick,
    std::uint64_t amount,
    TimeSkipUnit unit,
    std::string requester_id = {});

enum class TimeSkipStatus : std::uint8_t
{
    completed,
    interrupted_by_critical_event,
    cancelled,
    failed
};

struct TimeSkipResult final
{
    TimeSkipStatus status{TimeSkipStatus::failed};
    core::time::WorldTick start_tick{0};
    core::time::WorldTick target_tick{0};
    core::time::WorldTick last_successful_tick{0};
    std::uint64_t segments_processed{0};
    std::string message;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return status == TimeSkipStatus::completed
            || status == TimeSkipStatus::interrupted_by_critical_event;
    }
};

/// Synchronously coordinates a requested time interval through the existing
/// Runtime and ScheduledEventPipeline. It never writes WorldClock directly.
class TimeSkipController final
{
public:
    using CancellationProbe = std::function<bool()>;

    TimeSkipController(
        SimulationRuntime& runtime,
        const ScheduledEventPipeline& scheduled_pipeline);

    [[nodiscard]] TimeSkipResult execute(
        const TimeSkipRequest& request,
        CancellationProbe cancellation_probe = {});

private:
    SimulationRuntime& runtime_;
    const ScheduledEventPipeline& scheduled_pipeline_;
};

} // namespace eldoria::simulation
