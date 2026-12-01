#pragma once

#include "eldoria/core/time/monotonic_clock.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/world_clock.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace eldoria::simulation
{

class TimeSkipController;
struct SimulationRuntimeTestAccess;

/// Converts measured real elapsed time into available fixed 60 Hz world ticks.
/// Tick execution is delegated to SimulationPipeline; only a successful
/// pipeline commit advances WorldClock and consumes one pending tick.
class SimulationRuntime final
{
    friend struct SimulationRuntimeTestAccess;
    friend class TimeSkipController;

public:
    explicit SimulationRuntime(WorldClock& world_clock) noexcept;
    SimulationRuntime(
        WorldClock& world_clock,
        core::time::MonotonicClock& monotonic_clock) noexcept;
    SimulationRuntime(
        WorldClock& world_clock,
        SimulationPipeline& pipeline) noexcept;
    SimulationRuntime(
        WorldClock& world_clock,
        SimulationPipeline& pipeline,
        core::time::MonotonicClock& monotonic_clock) noexcept;

    /// Accumulates elapsed real time. Fractional and whole ticks are carried.
    /// While paused, elapsed time is ignored.
    [[nodiscard]] core::time::WorldTick accumulate_elapsed(
        std::chrono::nanoseconds elapsed);

    /// Samples the attached monotonic clock. The first sample establishes
    /// a baseline. Throws if no clock is attached or sampling is invalid.
    [[nodiscard]] core::time::WorldTick accumulate_from_monotonic_clock();

    /// Executes one pending tick. Returns false when paused or no tick is
    /// pending. Phase failures preserve the tick; commit failures fail-stop.
    [[nodiscard]] bool step_one_tick();

    [[nodiscard]] core::time::WorldTick pending_ticks() const noexcept;
    void set_paused(bool paused);
    [[nodiscard]] bool is_paused() const noexcept;

    [[nodiscard]] bool is_faulted() const noexcept;
    [[nodiscard]] const std::string& fault_message() const noexcept;

private:
    static constexpr std::uint64_t nanoseconds_per_second = 1'000'000'000ULL;

    /// TimeSkipController-only path. It executes the same pipeline tick as
    /// step_one_tick but does not consume the real-time carry accumulator.
    /// Excludes wall time spent executing an explicit time skip from the next
    /// normal real-time accumulation while preserving the fractional tick carry.
    void reset_monotonic_baseline() noexcept;
    [[nodiscard]] bool execute_time_skip_tick(
        core::time::WorldTick expected_previous_tick);
    [[nodiscard]] bool execute_tick(
        bool consume_pending_tick,
        core::time::WorldTick expected_previous_tick);

    WorldClock& world_clock_;
    SimulationPipeline default_pipeline_{};
    SimulationPipeline* pipeline_{nullptr};
    core::time::MonotonicClock* monotonic_clock_{nullptr};
    std::uint64_t last_monotonic_sample_{0};
    bool has_monotonic_sample_{false};
    std::uint64_t fractional_tick_numerator_{0};
    core::time::WorldTick pending_ticks_{0};
    bool paused_{false};
    bool faulted_{false};
    std::string fault_message_{};
};

} // namespace eldoria::simulation
