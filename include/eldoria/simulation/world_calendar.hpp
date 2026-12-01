#pragma once
#include "eldoria/core/time/world_tick.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
namespace eldoria::simulation {
enum class WorldSeason : std::uint8_t { spring, summer, autumn, winter };
[[nodiscard]] constexpr std::string_view season_name(WorldSeason s) noexcept {
 switch(s){case WorldSeason::spring:return "İlkbahar";case WorldSeason::summer:return "Yaz";case WorldSeason::autumn:return "Sonbahar";case WorldSeason::winter:return "Kış";} return {};
}
struct WorldCalendarMonth final { std::string name; std::vector<std::string> day_names; };
struct WorldCalendarSeasonRange final { WorldSeason season; std::uint8_t first_month; std::uint8_t last_month; };
struct WorldCalendarDefinition final {
 std::string id; std::uint32_t version{1},ticks_per_second{60},seconds_per_minute{60},minutes_per_hour{60},hours_per_day{24};
 std::vector<WorldCalendarMonth> months; std::vector<WorldCalendarSeasonRange> seasons;
 void validate() const; [[nodiscard]] static WorldCalendarDefinition standard_eldoria(); [[nodiscard]] std::uint64_t ticks_per_day() const;
};
struct WorldCalendarEpoch final {
 core::time::WorldTick start_tick{0}; std::uint64_t year{1}; std::uint8_t month{1},day{1},hour{0},minute{0},second{0},tick_in_second{0};
};
struct WorldCalendarDate final {
 std::uint64_t year{1}; std::uint16_t day_of_year{1}; std::uint8_t month{1},day{1},hour{0},minute{0},second{0},tick_in_second{0};
 WorldSeason season{WorldSeason::spring}; std::string_view month_name,day_name,season_label;
};
struct ProceduralCalendarStartRange final { std::uint64_t minimum_year{1},maximum_year{10'000}; };
class WorldCalendar final {
public:
 WorldCalendar(const WorldCalendarDefinition&,WorldCalendarEpoch);
 [[nodiscard]] WorldCalendarDate date_at(core::time::WorldTick) const;
 [[nodiscard]] const WorldCalendarEpoch& epoch() const noexcept{return epoch_;}
private: const WorldCalendarDefinition& definition_; WorldCalendarEpoch epoch_;
};
[[nodiscard]] WorldCalendarEpoch make_procedural_calendar_epoch(const WorldCalendarDefinition&,std::uint64_t,std::string_view,ProceduralCalendarStartRange={},core::time::WorldTick=0);
} // namespace eldoria::simulation
