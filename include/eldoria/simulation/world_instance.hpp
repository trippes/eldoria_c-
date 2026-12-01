#pragma once

#include "eldoria/simulation/world_clock.hpp"
#include "eldoria/simulation/world_definition.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

namespace eldoria::simulation
{

class ActionSystem;
struct ActionSystemTestAccess;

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
          calendar_epoch_{calendar_epoch},
          calendar_{make_calendar(definition_, calendar_epoch_)}
    {
    }

    [[nodiscard]] static std::unique_ptr<WorldInstance> restore(
        std::shared_ptr<const WorldDefinition> definition,
        WorldCalendarEpoch epoch,
        core::time::WorldTick current_tick)
    {
        return std::unique_ptr<WorldInstance>{
            new WorldInstance{std::move(definition), epoch, current_tick, RestoreTag{}}};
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

    [[nodiscard]] const WorldCalendar& calendar() const noexcept
    {
        return calendar_;
    }

private:
    struct RestoreTag final {};

    WorldInstance(std::shared_ptr<const WorldDefinition> definition,
        WorldCalendarEpoch epoch, core::time::WorldTick current_tick, RestoreTag)
        : definition_{std::move(definition)}, world_clock_{current_tick},
          calendar_epoch_{epoch}, calendar_{make_calendar(definition_, calendar_epoch_)}
    {
    }

    friend class ActionSystem;
    friend struct ActionSystemTestAccess;
    ActionSystem* action_system_{nullptr};
    bool action_system_created_{false};

    [[nodiscard]] static WorldCalendar make_calendar(
        const std::shared_ptr<const WorldDefinition>& definition,
        const WorldCalendarEpoch& epoch)
    {
        if (!definition)
        {
            throw std::invalid_argument{"WorldInstance requires a WorldDefinition"};
        }
        if (epoch.start_tick != 0)
        {
            throw std::invalid_argument{"A new WorldInstance must begin at WorldTick zero"};
        }
        return WorldCalendar{definition->calendar_definition(), epoch};
    }

    std::shared_ptr<const WorldDefinition> definition_;
    WorldClock world_clock_;
    WorldCalendarEpoch calendar_epoch_;
    WorldCalendar calendar_;
};

} // namespace eldoria::simulation
