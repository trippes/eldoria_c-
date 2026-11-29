#pragma once

#include "eldoria/core/time/world_tick.hpp"

#include <stdexcept>

namespace eldoria::simulation
{
class SimulationRuntime;
}

namespace eldoria::core::time
{

/// Stores the authoritative tick position of one World Instance.
///
/// Reading the clock is public. Advancing it is reserved for
/// SimulationRuntime so gameplay systems cannot mutate world time directly.
class WorldClock final
{
public:
    explicit constexpr WorldClock(WorldTick initial_tick = 0) noexcept
        : current_tick_{initial_tick}
    {
    }

    [[nodiscard]] constexpr WorldTick now() const noexcept
    {
        return current_tick_;
    }

private:
    friend class eldoria::simulation::SimulationRuntime;

    constexpr void advance_to(WorldTick target_tick)
    {
        if (target_tick < current_tick_)
        {
            throw std::logic_error{"WorldClock cannot move backwards"};
        }

        current_tick_ = target_tick;
    }

    WorldTick current_tick_;
};

} // namespace eldoria::core::time
