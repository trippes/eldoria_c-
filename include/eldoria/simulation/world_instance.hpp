#pragma once

#include "eldoria/simulation/world_clock.hpp"
#include "eldoria/simulation/world_definition.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

namespace eldoria::simulation
{

/// Minimal time ownership model for one independent World Instance.
/// The instance owns its authoritative WorldClock and its calendar epoch;
/// its immutable WorldDefinition may be shared with other instances.
class WorldInstance final
{
public:
    WorldInstance(
        std::shared_ptr<const WorldDefinition> definition,
        WorldCalendarEpoch calendar_epoch)
        : definition_{std::move(definition)},
          world_clock_{calendar_epoch.start_tick},
          calendar_epoch_{calendar_epoch}
    {
        if (!definition_)
        {
            throw std::invalid_argument{"WorldInstance requires a WorldDefinition"};
        }
        if (calendar_epoch_.start_tick != 0)
        {
            throw std::invalid_argument{"A new WorldInstance must begin at WorldTick zero"};
        }
        static_cast<void>(calendar());
    }

    WorldInstance(const WorldInstance&) = delete;
    WorldInstance& operator=(const WorldInstance&) = delete;
    WorldInstance(WorldInstance&&) = delete;
    WorldInstance& operator=(WorldInstance&&) = delete;

    [[nodiscard]] WorldClock& world_clock() noexcept { return world_clock_; }
    [[nodiscard]] const WorldClock& world_clock() const noexcept { return world_clock_; }

    [[nodiscard]] const WorldCalendarEpoch& calendar_epoch() const noexcept
    {
        return calendar_epoch_;
    }

    [[nodiscard]] const WorldDefinition& definition() const noexcept
    {
        return *definition_;
    }

    [[nodiscard]] WorldCalendar calendar() const
    {
        return WorldCalendar{definition_->calendar_definition(), calendar_epoch_};
    }

private:
    std::shared_ptr<const WorldDefinition> definition_;
    WorldClock world_clock_;
    WorldCalendarEpoch calendar_epoch_;
};

} // namespace eldoria::simulation
