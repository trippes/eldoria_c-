#pragma once

#include "eldoria/core/time/world_tick.hpp"

#include <cstdint>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

namespace eldoria::simulation
{

enum class WorldSeason : std::uint8_t
{
    spring,
    summer,
    autumn,
    winter
};

[[nodiscard]] constexpr std::string_view season_name(WorldSeason season) noexcept
{
    switch (season)
    {
    case WorldSeason::spring: return "İlkbahar";
    case WorldSeason::summer: return "Yaz";
    case WorldSeason::autumn: return "Sonbahar";
    case WorldSeason::winter: return "Kış";
    }
    return {};
}

struct WorldCalendarMonth final
{
    std::string name;
};

struct WorldCalendarSeasonRange final
{
    WorldSeason season;
    std::uint8_t first_month;
    std::uint8_t last_month;
};

struct WorldCalendarDefinition final
{
    std::string id;
    std::uint32_t version{1};
    std::uint32_t ticks_per_second{60};
    std::uint32_t seconds_per_minute{60};
    std::uint32_t minutes_per_hour{60};
    std::uint32_t hours_per_day{24};
    std::vector<WorldCalendarMonth> months;
    std::vector<std::string> day_names;
    std::vector<WorldCalendarSeasonRange> seasons;

    void validate() const;
    [[nodiscard]] std::uint64_t ticks_per_day() const;
};

/// Loads a versioned, pipe-delimited calendar asset. The stream remains owned
/// by the caller; malformed or incomplete records throw std::invalid_argument.
[[nodiscard]] WorldCalendarDefinition load_world_calendar_definition(std::istream& input);

struct WorldCalendarEpoch final
{
    core::time::WorldTick start_tick{0};
    std::uint64_t year{1};
    std::uint8_t month{1};
    std::uint8_t day{1};
    std::uint8_t hour{0};
    std::uint8_t minute{0};
    std::uint8_t second{0};
    std::uint8_t tick_in_second{0};
};

struct WorldCalendarDate final
{
    std::uint64_t year{1};
    std::uint16_t day_of_year{1};
    std::uint8_t month{1};
    std::uint8_t day{1};
    std::uint8_t hour{0};
    std::uint8_t minute{0};
    std::uint8_t second{0};
    std::uint8_t tick_in_second{0};
    WorldSeason season{WorldSeason::spring};
    std::string month_name;
    std::string day_name;
    std::string season_label;
};

struct ProceduralCalendarStartRange final
{
    std::uint64_t minimum_year{1};
    std::uint64_t maximum_year{10'000};
};

class WorldCalendar final
{
public:
    WorldCalendar(const WorldCalendarDefinition& definition, WorldCalendarEpoch epoch);

    [[nodiscard]] WorldCalendarDate date_at(core::time::WorldTick tick) const;
    [[nodiscard]] const WorldCalendarEpoch& epoch() const noexcept { return epoch_; }

private:
    WorldCalendarDefinition definition_;
    WorldCalendarEpoch epoch_;
};

[[nodiscard]] WorldCalendarEpoch make_procedural_calendar_epoch(
    const WorldCalendarDefinition& definition,
    std::uint64_t world_seed,
    std::string_view stable_instance_key,
    ProceduralCalendarStartRange year_range = {},
    core::time::WorldTick start_tick = 0);

} // namespace eldoria::simulation
