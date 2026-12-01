#include "eldoria/simulation/world_calendar.hpp"
#include "eldoria/simulation/world_clock.hpp"
#include "eldoria/simulation/world_instance.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <chrono>
#include <fstream>
#include <memory>
#include <iterator>
#include <sstream>
#include <string>
#include <type_traits>
#include <limits>
#include <stdexcept>
using namespace eldoria::simulation;using eldoria::core::time::WorldTick;

namespace
{
WorldCalendarDefinition standard_calendar()
{
    const std::string path = std::string{ELDORIA_SOURCE_DIR} + "/content/calendars/eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input) throw std::runtime_error{"Could not open standard Eldoria calendar asset: " + path};
    return load_world_calendar_definition(input);
}
} // namespace

static_assert(!std::is_copy_constructible_v<WorldInstance>);
static_assert(!std::is_move_constructible_v<WorldInstance>);
static_assert(!std::is_copy_assignable_v<WorldDefinition>);
static_assert(!std::is_move_assignable_v<WorldDefinition>);

TEST_CASE("Standard calendar contains the fixed 12 months and 30 named days"){
 auto d=standard_calendar();REQUIRE(d.months.size()==12);REQUIRE(d.ticks_per_day()==5'184'000);REQUIRE(d.months[0].name=="Averun");REQUIRE(d.months[11].name=="Qaselya");REQUIRE(d.day_names[0]=="Aruven");REQUIRE(d.day_names[29]=="Doveth");
}
TEST_CASE("Definition validation rejects invalid month, day, and season data"){
 auto d=standard_calendar();d.months.pop_back();REQUIRE_THROWS_AS(d.validate(),std::invalid_argument);
 d=standard_calendar();d.day_names[1]=d.day_names[0];REQUIRE_THROWS_AS(d.validate(),std::invalid_argument);
 d=standard_calendar();d.seasons[2].first_month=8;REQUIRE_THROWS_AS(d.validate(),std::invalid_argument);
 d=standard_calendar();d.seasons[0].label.clear();REQUIRE_THROWS_AS(d.validate(),std::invalid_argument);
 d=standard_calendar();d.seasons[1].label=d.seasons[0].label;REQUIRE_THROWS_AS(d.validate(),std::invalid_argument);
}
TEST_CASE("Tick zero is the instance date and one tick advances one sixtieth second"){
 auto d=standard_calendar();WorldCalendar c{d,{0,2500,12,30,23,59,59,59}};auto a=c.date_at(0);REQUIRE(a.year==2500);REQUIRE(a.season==WorldSeason::winter);REQUIRE(a.month_name=="Qaselya");auto b=c.date_at(1);REQUIRE(b.year==2501);REQUIRE(b.month==1);REQUIRE(b.day==1);REQUIRE(b.hour==0);REQUIRE(b.tick_in_second==0);REQUIRE(b.season==WorldSeason::spring);
}
TEST_CASE("Month, season, and year boundaries are exact"){
 auto d=standard_calendar();WorldCalendar c{d,{}};constexpr WorldTick day=5'184'000;
 for(std::uint64_t m=0;m<12;++m){auto a=c.date_at(m*30*day);auto b=c.date_at((m*30+29)*day);REQUIRE(a.month==m+1);REQUIRE(a.day==1);REQUIRE(b.month==m+1);REQUIRE(b.day==30);}
 REQUIRE(c.date_at(0).season==WorldSeason::spring);
 REQUIRE(c.date_at(0).season_label=="İlkbahar");
 REQUIRE(c.date_at(90*day-1).season_label=="İlkbahar");
 REQUIRE(c.date_at(90*day).season==WorldSeason::summer);
 REQUIRE(c.date_at(90*day).season_label=="Yaz");
 REQUIRE(c.date_at(180*day-1).season_label=="Yaz");
 REQUIRE(c.date_at(180*day).season==WorldSeason::autumn);
 REQUIRE(c.date_at(180*day).season_label=="Sonbahar");
 REQUIRE(c.date_at(270*day-1).season_label=="Sonbahar");
 REQUIRE(c.date_at(270*day).season==WorldSeason::winter);
 REQUIRE(c.date_at(270*day).season_label=="Kış");
 REQUIRE(c.date_at(360*day-1).season==WorldSeason::winter);
 auto end=c.date_at(360*day-1);REQUIRE(end.year==1);REQUIRE(end.month==12);REQUIRE(end.day==30);auto next=c.date_at(360*day);REQUIRE(next.year==2);REQUIRE(next.month==1);REQUIRE(next.day==1);
 auto later=c.date_at(10*360*day+17*day);REQUIRE(later.year==11);REQUIRE(later.day==18);
}
TEST_CASE("Two instances sharing a definition have independent epoch dates"){
 auto d=standard_calendar();WorldCalendar a{d,{0,1500,4,1}},b{d,{0,2500,10,1}};REQUIRE(a.date_at(0).season==WorldSeason::summer);REQUIRE(b.date_at(0).season==WorldSeason::winter);REQUIRE(a.date_at(0).year==1500);REQUIRE(b.date_at(0).year==2500);
}
TEST_CASE("Nonzero epoch tick is honored and earlier tick rejected"){
 auto d=standard_calendar();WorldCalendar c{d,{500,12,2,3}};REQUIRE(c.date_at(500).year==12);REQUIRE_THROWS_AS(c.date_at(499),std::invalid_argument);
}
TEST_CASE("Procedural epoch is deterministic and respects year range"){
 auto d=standard_calendar();auto a=make_procedural_calendar_epoch(d,123,"instance-a",{1500,1500});auto b=make_procedural_calendar_epoch(d,123,"instance-a",{1500,1500});auto other=make_procedural_calendar_epoch(d,123,"instance-b",{2500,2500});REQUIRE(a.year==1500);REQUIRE(a.month==b.month);REQUIRE(a.day==b.day);REQUIRE(a.hour==b.hour);REQUIRE(a.minute==b.minute);REQUIRE(a.second==b.second);REQUIRE(a.tick_in_second==b.tick_in_second);REQUIRE(a.start_tick==b.start_tick);REQUIRE(other.year==2500);REQUIRE(a.month>=1);REQUIRE(a.month<=12);REQUIRE(a.day>=1);REQUIRE(a.day<=30);
}
TEST_CASE("Invalid epoch values and procedural inputs are rejected"){
 auto d=standard_calendar();REQUIRE_THROWS_AS((WorldCalendar{d,{0,0,1,1}}),std::invalid_argument);REQUIRE_THROWS_AS((WorldCalendar{d,{0,1,13,1}}),std::invalid_argument);REQUIRE_THROWS_AS((WorldCalendar{d,{0,1,1,31}}),std::invalid_argument);REQUIRE_THROWS_AS((WorldCalendar{d,{0,1,1,1,24}}),std::invalid_argument);REQUIRE_THROWS_AS((WorldCalendar{d,{0,1,1,1,0,0,0,60}}),std::invalid_argument);REQUIRE_THROWS_AS(make_procedural_calendar_epoch(d,1,"",{1,10}),std::invalid_argument);REQUIRE_THROWS_AS(make_procedural_calendar_epoch(d,1,"key",{10,1}),std::invalid_argument);
}
TEST_CASE("Maximum year and maximum tick failures never wrap"){
 auto d=standard_calendar();WorldCalendar c{d,{0,std::numeric_limits<std::uint64_t>::max(),12,30}};REQUIRE(c.date_at(0).year==std::numeric_limits<std::uint64_t>::max());REQUIRE_THROWS_AS(c.date_at(5'184'000),std::overflow_error);
 WorldCalendar ordinary{d,{}};auto date=ordinary.date_at(std::numeric_limits<WorldTick>::max());REQUIRE(date.year>1);
}
TEST_CASE("Calendar projection leaves WorldClock untouched"){
 auto d=standard_calendar();eldoria::simulation::WorldClock clock{42};WorldCalendar c{d,{0,7,1,1}};static_cast<void>(c.date_at(clock.now()));REQUIRE(clock.now()==42);
}

TEST_CASE("All canonical month and day names retain their exact order"){
 const auto d=standard_calendar();
 const std::array<std::string_view,12> expected_months{"Averun","Zelvaya","Noryeth","Kavira","Thalune","Merovai","Seyraka","Vunelith","Orzena","Lyravon","Demeru","Qaselya"};
 const std::array<std::string_view,30> expected_days{"Aruven","Belthir","Cazora","Delyth","Evrani","Feylor","Gaveth","Hyruna","Izelor","Javeth","Koryn","Lethai","Mavora","Neyrin","Othava","Peryth","Qelun","Raveth","Sylora","Tavrin","Uvelis","Voryn","Welyra","Xevora","Ythalen","Zoravi","Alyndor","Brevai","Ceryn","Doveth"};
 for(std::size_t i=0;i<expected_months.size();++i){REQUIRE(d.months[i].name==expected_months[i]);}
 for(std::size_t j=0;j<expected_days.size();++j){REQUIRE(d.day_names[j]==expected_days[j]);}
}
TEST_CASE("Day and clock-unit boundaries advance without losing ticks"){
 const auto d=standard_calendar();WorldCalendar c{d,{}};
 auto last_tick_of_day=c.date_at(5'183'999);REQUIRE(last_tick_of_day.hour==23);REQUIRE(last_tick_of_day.minute==59);REQUIRE(last_tick_of_day.second==59);REQUIRE(last_tick_of_day.tick_in_second==59);
 auto next_day=c.date_at(5'184'000);REQUIRE(next_day.day==2);REQUIRE(next_day.hour==0);
 auto next_second=c.date_at(60);REQUIRE(next_second.second==1);
 auto next_minute=c.date_at(3'600);REQUIRE(next_minute.minute==1);REQUIRE(next_minute.second==0);
 auto next_hour=c.date_at(216'000);REQUIRE(next_hour.hour==1);REQUIRE(next_hour.minute==0);
}

TEST_CASE("WorldCalendar keeps a validated immutable definition snapshot"){
 auto definition=standard_calendar();WorldCalendar calendar{definition,{}};definition.months[0].name="Mutated";definition.day_names[0]="MutatedDay";auto date=calendar.date_at(0);REQUIRE(date.month_name=="Averun");REQUIRE(date.day_name=="Aruven");
}


TEST_CASE("Versioned calendar asset is loaded from data and rejects malformed records")
{
    const auto definition = standard_calendar();
    REQUIRE(definition.id == "eldoria.standard");
    REQUIRE(definition.version == 1);
    REQUIRE(definition.months.size() == 12);
    REQUIRE(definition.seasons[0].label == "İlkbahar");
    REQUIRE(definition.seasons[1].label == "Yaz");
    REQUIRE(definition.seasons[2].label == "Sonbahar");
    REQUIRE(definition.seasons[3].label == "Kış");
    REQUIRE(definition.day_names.size() == 30);

    std::istringstream malformed{
        "ELDORIA_CALENDAR|2|bad|1|60|60|60|24\n"
        "SEASON|spring|İlkbahar|1|3\n"
    };
    REQUIRE_THROWS_AS(load_world_calendar_definition(malformed), std::invalid_argument);
}

TEST_CASE("Definition rejects duplicate day names in the shared 30-day cycle")
{
    auto definition = standard_calendar();
    definition.day_names[1] = definition.day_names[0];
    REQUIRE_THROWS_AS(definition.validate(), std::invalid_argument);
}

TEST_CASE("WorldDefinition is shared while each WorldInstance owns its epoch and clock")
{
    auto definition = std::make_shared<const WorldDefinition>(standard_calendar());
    WorldInstance summer{definition, WorldCalendarEpoch{0, 1500, 4, 1}};
    WorldInstance winter{definition, WorldCalendarEpoch{0, 2500, 10, 1}};

    REQUIRE(summer.world_clock().now() == 0);
    REQUIRE(winter.world_clock().now() == 0);
    REQUIRE(&summer.definition() == definition.get());
    REQUIRE(&winter.definition() == definition.get());
    REQUIRE(summer.calendar_epoch().year == 1500);
    REQUIRE(winter.calendar_epoch().year == 2500);

    const auto summer_date = summer.calendar().date_at(summer.world_clock().now());
    const auto winter_date = winter.calendar().date_at(winter.world_clock().now());
    REQUIRE(summer_date.season == WorldSeason::summer);
    REQUIRE(winter_date.season == WorldSeason::winter);
    REQUIRE(summer_date.year == 1500);
    REQUIRE(winter_date.year == 2500);
}

TEST_CASE("New WorldInstance rejects nonzero starting tick and invalid epoch")
{
    auto definition = std::make_shared<const WorldDefinition>(standard_calendar());
    REQUIRE_THROWS_AS((WorldInstance{definition, WorldCalendarEpoch{1, 1500, 1, 1}}), std::invalid_argument);
    REQUIRE_THROWS_AS((WorldInstance{definition, WorldCalendarEpoch{0, 0, 1, 1}}), std::invalid_argument);
    REQUIRE_THROWS_AS((WorldInstance{nullptr, WorldCalendarEpoch{0, 1500, 1, 1}}), std::invalid_argument);
}

TEST_CASE("WorldInstance calendar follows only Runtime-committed WorldClock ticks")
{
    auto definition = std::make_shared<const WorldDefinition>(standard_calendar());
    WorldInstance instance{definition, WorldCalendarEpoch{0, 1500, 4, 1}};
    SimulationRuntime runtime{instance.world_clock()};

    REQUIRE(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}) == 1);
    REQUIRE(instance.world_clock().now() == 0);
    REQUIRE(runtime.step_one_tick());
    REQUIRE(instance.world_clock().now() == 1);

    const auto date = instance.calendar().date_at(instance.world_clock().now());
    REQUIRE(date.year == 1500);
    REQUIRE(date.month == 4);
    REQUIRE(date.day == 1);
    REQUIRE(date.tick_in_second == 1);
}

TEST_CASE("Procedural epoch can initialize a WorldInstance at tick zero")
{
    auto definition = std::make_shared<const WorldDefinition>(standard_calendar());
    const auto epoch = make_procedural_calendar_epoch(
        definition->calendar_definition(), 2026, "campaign-01", {2500, 2500});
    WorldInstance instance{definition, epoch};

    REQUIRE(instance.world_clock().now() == 0);
    const auto date = instance.calendar().date_at(0);
    REQUIRE(date.year == 2500);
    REQUIRE(date.month >= 1);
    REQUIRE(date.month <= 12);
    REQUIRE(date.day >= 1);
    REQUIRE(date.day <= 30);
}

TEST_CASE("Versioned calendar asset accepts Windows CRLF line endings")
{
    const std::string path = std::string{ELDORIA_SOURCE_DIR}
        + "/content/calendars/eldoria.standard.v1.calendar";
    std::ifstream file{path};
    REQUIRE(file.good());
    const std::string original{
        std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    std::string crlf;
    crlf.reserve(original.size() + 32);
    for (const char character : original)
    {
        if (character == '\n')
        {
            crlf += "\r\n";
        }
        else
        {
            crlf += character;
        }
    }

    std::istringstream input{crlf};
    const auto definition = load_world_calendar_definition(input);
    REQUIRE(definition.id == "eldoria.standard");
    REQUIRE(definition.months[11].name == "Qaselya");
    REQUIRE(definition.day_names[29] == "Doveth");
}


TEST_CASE("WorldInstance restore factory rebuilds its authoritative clock at saved tick")
{
    auto definition = std::make_shared<const WorldDefinition>(standard_calendar());
    const WorldCalendarEpoch epoch{0, 2500, 12, 30, 23, 59, 59, 59};
    auto restored = WorldInstance::restore(definition, epoch, 1234);
    REQUIRE(restored->world_clock().now() == 1234);
    REQUIRE(restored->calendar_epoch().year == 2500);
    REQUIRE(restored->calendar().date_at(1234).year >= 2500);
}
