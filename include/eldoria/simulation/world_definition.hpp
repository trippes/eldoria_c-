#pragma once

#include "eldoria/simulation/world_calendar.hpp"

#include <utility>

namespace eldoria::simulation
{

/// Immutable definition-level data shared by World Instances.
/// Calendar templates belong here; procedural start dates do not.
class WorldDefinition final
{
public:
    explicit WorldDefinition(WorldCalendarDefinition calendar)
        : calendar_{std::move(calendar)}
    {
        calendar_.validate();
    }

    WorldDefinition& operator=(const WorldDefinition&) = delete;
    WorldDefinition& operator=(WorldDefinition&&) = delete;

    [[nodiscard]] const WorldCalendarDefinition& calendar_definition() const noexcept
    {
        return calendar_;
    }

private:
    WorldCalendarDefinition calendar_;
};

} // namespace eldoria::simulation
