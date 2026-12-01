#include "eldoria/simulation/world_calendar.hpp"
#include <array>
#include <limits>
#include <stdexcept>
#include <utility>
namespace eldoria::simulation { namespace {
constexpr std::array<std::string_view,12> canonical_month_names{"Averun","Zelvaya","Noryeth","Kavira","Thalune","Merovai","Seyraka","Vunelith","Orzena","Lyravon","Demeru","Qaselya"};
constexpr std::array<std::string_view,30> days{"Aruven","Belthir","Cazora","Delyth","Evrani","Feylor","Gaveth","Hyruna","Izelor","Javeth","Koryn","Lethai","Mavora","Neyrin","Othava","Peryth","Qelun","Raveth","Sylora","Tavrin","Uvelis","Voryn","Welyra","Xevora","Ythalen","Zoravi","Alyndor","Brevai","Ceryn","Doveth"};
std::uint64_t mix(std::uint64_t x) noexcept {x+=0x9E3779B97F4A7C15ULL;x=(x^(x>>30U))*0xBF58476D1CE4E5B9ULL;x=(x^(x>>27U))*0x94D049BB133111EBULL;return x^(x>>31U);}
std::uint64_t key_hash(std::string_view s) noexcept {std::uint64_t h=14695981039346656037ULL;for(unsigned char c:s){h^=c;h*=1099511628211ULL;}return h;}
std::uint64_t time_ticks(const WorldCalendarDefinition& d,const WorldCalendarEpoch& e){return (((std::uint64_t(e.hour)*60+e.minute)*60+e.second)*d.ticks_per_second)+e.tick_in_second;}
void check_epoch(const WorldCalendarDefinition& d,const WorldCalendarEpoch& e){
 if(!e.year||e.month<1||e.month>12||e.day<1||e.day>30)throw std::invalid_argument("Invalid WorldCalendar epoch date");
 if(e.hour>=24||e.minute>=60||e.second>=60||e.tick_in_second>=d.ticks_per_second)throw std::invalid_argument("Invalid WorldCalendar epoch time");
}
}
void WorldCalendarDefinition::validate() const {
 if(id.empty()||!version)throw std::invalid_argument("Calendar identity/version invalid");
 if(!ticks_per_second||seconds_per_minute!=60||minutes_per_hour!=60||hours_per_day!=24)throw std::invalid_argument("Calendar time ratios invalid");
 if(months.size()!=12)throw std::invalid_argument("Calendar must define 12 months");
 for(std::size_t i=0;i<months.size();++i){
  if(months[i].name.empty()||months[i].day_names.size()!=30)throw std::invalid_argument("Each month needs a name and 30 days");
  for(std::size_t j=i+1;j<months.size();++j)if(months[i].name==months[j].name)throw std::invalid_argument("Duplicate month name");
  for(std::size_t a=0;a<30;++a){if(months[i].day_names[a].empty())throw std::invalid_argument("Empty day name");for(std::size_t b=a+1;b<30;++b)if(months[i].day_names[a]==months[i].day_names[b])throw std::invalid_argument("Duplicate day name in month");}
 }
 constexpr std::array<WorldCalendarSeasonRange,4> expected{{{WorldSeason::spring,1,3},{WorldSeason::summer,4,6},{WorldSeason::autumn,7,9},{WorldSeason::winter,10,12}}};
 if(seasons.size()!=4)throw std::invalid_argument("Calendar must define four seasons");
 for(std::size_t i=0;i<4;++i)if(seasons[i].season!=expected[i].season||seasons[i].first_month!=expected[i].first_month||seasons[i].last_month!=expected[i].last_month)throw std::invalid_argument("Invalid season month ranges");
 if(ticks_per_day()!=5'184'000)throw std::invalid_argument("Eldoria day must be 5,184,000 ticks");
}
std::uint64_t WorldCalendarDefinition::ticks_per_day() const {
 std::uint64_t n=ticks_per_second;for(std::uint32_t f:{60U,60U,24U}){if(n>std::numeric_limits<std::uint64_t>::max()/f)throw std::overflow_error("ticks-per-day overflow");n*=f;}return n;
}
WorldCalendarDefinition WorldCalendarDefinition::standard_eldoria(){
 WorldCalendarDefinition d;d.id="eldoria.standard";for(auto m:canonical_month_names){WorldCalendarMonth item;item.name=m;for(auto day:days)item.day_names.emplace_back(day);d.months.push_back(std::move(item));}
 d.seasons={{WorldSeason::spring,1,3},{WorldSeason::summer,4,6},{WorldSeason::autumn,7,9},{WorldSeason::winter,10,12}};d.validate();return d;
}
WorldCalendar::WorldCalendar(const WorldCalendarDefinition& d,WorldCalendarEpoch e):definition_{d},epoch_{e}{definition_.validate();check_epoch(definition_,epoch_);}
WorldCalendarDate WorldCalendar::date_at(core::time::WorldTick tick) const {
 core::time::WorldTick elapsed{};if(!core::time::try_subtract(tick,epoch_.start_tick,elapsed))throw std::invalid_argument("Tick precedes calendar epoch");
 const auto per_day=definition_.ticks_per_day(),epoch_time=time_ticks(definition_,epoch_);
 const auto days_elapsed=elapsed/per_day,rem=elapsed%per_day,combined=epoch_time+rem,carry=combined/per_day,tod=combined%per_day;
 const auto start_doy=(std::uint64_t(epoch_.month)-1)*30+std::uint64_t(epoch_.day)-1;
 const auto total=days_elapsed+start_doy+carry,year_add=total/360,doy=total%360;
 if(year_add>std::numeric_limits<std::uint64_t>::max()-epoch_.year)throw std::overflow_error("Calendar year overflow");
 const auto mi=doy/30; const auto di=doy%30; const std::uint64_t tph=3600ULL*definition_.ticks_per_second; const std::uint64_t tpm=60ULL*definition_.ticks_per_second;
 const auto hour=tod/tph,after_h=tod%tph,minute=after_h/tpm,after_m=after_h%tpm,second=after_m/definition_.ticks_per_second,sub=after_m%definition_.ticks_per_second;
 const auto season=definition_.seasons[static_cast<std::size_t>(mi/3)].season;const auto& month=definition_.months[static_cast<std::size_t>(mi)];
 return {epoch_.year+year_add,static_cast<std::uint16_t>(doy+1),static_cast<std::uint8_t>(mi+1),static_cast<std::uint8_t>(di+1),static_cast<std::uint8_t>(hour),static_cast<std::uint8_t>(minute),static_cast<std::uint8_t>(second),static_cast<std::uint8_t>(sub),season,month.name,month.day_names[static_cast<std::size_t>(di)],std::string{season_name(season)}};
}
WorldCalendarEpoch make_procedural_calendar_epoch(const WorldCalendarDefinition& d,std::uint64_t seed,std::string_view key,ProceduralCalendarStartRange range,core::time::WorldTick start_tick){
 d.validate();if(key.empty()||!range.minimum_year||range.maximum_year<range.minimum_year)throw std::invalid_argument("Invalid procedural calendar inputs");
 const auto base=mix(seed^key_hash(key)),span=range.maximum_year-range.minimum_year+1,year=range.minimum_year+mix(base)%span,doy=mix(base^0xA0761D6478BD642FULL)%360,tod=mix(base^0xE7037ED1A0B428DBULL)%d.ticks_per_day();
 const auto tph=3600ULL*d.ticks_per_second,tpm=60ULL*d.ticks_per_second,hour=tod/tph,ah=tod%tph,minute=ah/tpm,am=ah%tpm,second=am/d.ticks_per_second,sub=am%d.ticks_per_second;
 return {start_tick,year,static_cast<std::uint8_t>(doy/30+1),static_cast<std::uint8_t>(doy%30+1),static_cast<std::uint8_t>(hour),static_cast<std::uint8_t>(minute),static_cast<std::uint8_t>(second),static_cast<std::uint8_t>(sub)};
}
} // namespace eldoria::simulation
