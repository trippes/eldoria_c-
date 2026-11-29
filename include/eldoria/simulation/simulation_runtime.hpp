#pragma once

#include "eldoria/core/time/world_clock.hpp"

#include <chrono>
#include <cstdint>

namespace eldoria::simulation
{

/// Converts measured real elapsed time into the world's fixed 60-tick/second
/// timeline. The runtime is the only component allowed to advance WorldClock.
///
/// Fractional tick time is carried between calls. Elapsed time is never
/// discarded to enforce a per-call update limit; system execution and
/// catch-up budgeting will be layered on top of this clock driver later.
class SimulationRuntime final
{
public:
    explicit SimulationRuntime(core::time::WorldClock& world_clock) noexcept;

    /// Advances the clock for the supplied elapsed real time.
    ///
    /// Returns the number of whole world ticks produced by this call.
    /// While paused, elapsed time is ignored and no fractional time accrues.
    /// Negative durations and tick overflow are rejected.
    [[nodiscard]] core::time::WorldTick advance_elapsed(
        std::chrono::nanoseconds elapsed);

    void set_paused(bool paused) noexcept;

    [[nodiscard]] bool is_paused() const noexcept;

private:
    static constexpr std::uint64_t nanoseconds_per_second = 1'000'000'000ULL;

    core::time::WorldClock& world_clock_;
    std::uint64_t fractional_tick_numerator_{0};
    bool paused_{false};
};

} // namespace eldoria::simulation
