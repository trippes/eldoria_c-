#pragma once

#include "eldoria/core/time/monotonic_clock.hpp"
#include "eldoria/simulation/world_clock.hpp"

#include <chrono>
#include <cstdint>

namespace eldoria::simulation
{

/// Converts measured real elapsed time into available fixed 60 Hz world ticks.
///
/// Elapsed-time accumulation and simulation-step execution are deliberately
/// separate. Newly produced ticks remain pending until step_one_tick() is
/// called, so the world clock never moves ahead of executed simulation steps.
class SimulationRuntime final
{
public:
    explicit SimulationRuntime(WorldClock& world_clock) noexcept;
    SimulationRuntime(
        WorldClock& world_clock,
        core::time::MonotonicClock& monotonic_clock) noexcept;

    /// Accumulates elapsed real time and returns the number of newly produced
    /// whole ticks. Fractional tick time and pending whole ticks are carried.
    /// While paused, elapsed time is ignored.
    [[nodiscard]] core::time::WorldTick accumulate_elapsed(
        std::chrono::nanoseconds elapsed);

    /// Samples the attached monotonic clock and accumulates the elapsed time.
    /// The first sample establishes a baseline and produces no ticks.
    /// Throws std::logic_error if no monotonic clock was attached.
    /// Throws std::overflow_error if the measured interval cannot be represented.
    [[nodiscard]] core::time::WorldTick accumulate_from_monotonic_clock();

    /// Executes one clock step if a tick is pending.
    /// Returns false when no complete tick is available.
    [[nodiscard]] bool step_one_tick();

    [[nodiscard]] core::time::WorldTick pending_ticks() const noexcept;

    void set_paused(bool paused) noexcept;

    [[nodiscard]] bool is_paused() const noexcept;

private:
    static constexpr std::uint64_t nanoseconds_per_second = 1'000'000'000ULL;

    core::time::WorldClock& world_clock_;
    core::time::MonotonicClock* monotonic_clock_{nullptr};
    std::uint64_t last_monotonic_sample_{0};
    bool has_monotonic_sample_{false};
    std::uint64_t fractional_tick_numerator_{0};
    core::time::WorldTick pending_ticks_{0};
    bool paused_{false};
};

} // namespace eldoria::simulation
