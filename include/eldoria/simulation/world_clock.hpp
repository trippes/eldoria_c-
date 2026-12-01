#pragma once

#include "eldoria/core/time/world_tick.hpp"

#include <stdexcept>

namespace eldoria::simulation
{

struct ActionSystemTestAccess;

/// Stores the authoritative tick position of one World Instance.
///
/// Reading the clock is public. Advancing it is reserved for
/// SimulationRuntime so gameplay systems cannot mutate world time directly.
class WorldClock final
{
public:
    explicit constexpr WorldClock(core::time::WorldTick initial_tick = 0) noexcept
        : current_tick_{initial_tick}
    {
    }

    [[nodiscard]] constexpr core::time::WorldTick now() const noexcept
    {
        return current_tick_;
    }

private:
    friend class SimulationRuntime;
    friend struct ActionSystemTestAccess;

    void advance_to(core::time::WorldTick target_tick)
    {
        if (target_tick < current_tick_)
        {
            throw std::logic_error{"WorldClock cannot move backwards"};
        }

        current_tick_ = target_tick;
    }

    core::time::WorldTick current_tick_;
};

} // namespace eldoria::simulation
