#include "eldoria/simulation/world_calendar.hpp"

#include <array>
#include <charconv>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace eldoria::simulation
{
namespace
{

std::vector<std::string_view> split_fields(const std::string& line)
{
    std::vector<std::string_view> fields;
    std::size_t start = 0;
    while (true)
    {
        const auto separator = line.find('|', start);
        fields.emplace_back(line.data() + start,
            (separator == std::string::npos ? line.size() : separator) - start);
        if (separator == std::string::npos)
        {
            break;
        }
        start = separator + 1;
    }
    return fields;
}

template <typename Integer>
Integer parse_integer(std::string_view value, const char* field_name)
{
    Integer parsed{};
    const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
    {
        throw std::invalid_argument{std::string{"Invalid calendar "} + field_name};
    }
    return parsed;
}

WorldSeason parse_season(std::string_view value)
{
    if (value == "spring") return WorldSeason::spring;
    if (value == "summer") return WorldSeason::summer;
    if (value == "autumn") return WorldSeason::autumn;
    if (value == "winter") return WorldSeason::winter;
    throw std::invalid_argument{"Unknown calendar season"};
}

std::uint64_t mix(std::uint64_t value) noexcept
{
    value += 0x9E3779B97F4A7C15ULL;
    value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
}

std::uint64_t key_hash(std::string_view value) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char character : value)
    {
        hash ^= character;
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::uint64_t time_ticks(
    const WorldCalendarDefinition& definition,
    const WorldCalendarEpoch& epoch)
{
    return (((std::uint64_t{epoch.hour} * 60 + epoch.minute) * 60 + epoch.second)
        * definition.ticks_per_second) + epoch.tick_in_second;
}

void check_epoch(const WorldCalendarDefinition& definition, const WorldCalendarEpoch& epoch)
{
    if (epoch.year == 0 || epoch.month < 1 || epoch.month > 12
        || epoch.day < 1 || epoch.day > 30)
    {
        throw std::invalid_argument{"Invalid WorldCalendar epoch date"};
    }
    if (epoch.hour >= 24 || epoch.minute >= 60 || epoch.second >= 60
        || epoch.tick_in_second >= definition.ticks_per_second)
    {
        throw std::invalid_argument{"Invalid WorldCalendar epoch time"};
    }
}

} // namespace

void WorldCalendarDefinition::validate() const
{
    if (id.empty() || version == 0)
    {
        throw std::invalid_argument{"Calendar identity/version invalid"};
    }
    if (ticks_per_second != 60 || seconds_per_minute != 60
        || minutes_per_hour != 60 || hours_per_day != 24)
    {
        throw std::invalid_argument{"Eldoria calendar time ratios must be 60/60/60/24"};
    }
    if (months.size() != 12)
    {
        throw std::invalid_argument{"Calendar must define exactly 12 months"};
    }

    if (day_names.size() != 30)
    {
        throw std::invalid_argument{"Calendar must define exactly 30 day names"};
    }
    for (std::size_t day_index = 0; day_index < day_names.size(); ++day_index)
    {
        if (day_names[day_index].empty())
        {
            throw std::invalid_argument{"Calendar day names cannot be empty"};
        }
        for (std::size_t previous = 0; previous < day_index; ++previous)
        {
            if (day_names[previous] == day_names[day_index])
            {
                throw std::invalid_argument{"Duplicate day name in calendar day cycle"};
            }
        }
    }

    for (std::size_t month_index = 0; month_index < months.size(); ++month_index)
    {
        const auto& month = months[month_index];
        if (month.name.empty())
        {
            throw std::invalid_argument{"Calendar month names cannot be empty"};
        }
        for (std::size_t previous = 0; previous < month_index; ++previous)
        {
            if (months[previous].name == month.name)
            {
                throw std::invalid_argument{"Duplicate calendar month name"};
            }
        }
    }

    constexpr std::array<WorldSeason, 4> expected_seasons{{
        WorldSeason::spring,
        WorldSeason::summer,
        WorldSeason::autumn,
        WorldSeason::winter
    }};
    if (seasons.size() != expected_seasons.size())
    {
        throw std::invalid_argument{"Calendar must define exactly four seasons"};
    }
    for (std::size_t index = 0; index < expected_seasons.size(); ++index)
    {
        const auto& actual = seasons[index];
        const auto& expected = expected_seasons[index];
        const auto expected_first_month = static_cast<std::uint8_t>(index * 3 + 1);
        const auto expected_last_month = static_cast<std::uint8_t>(expected_first_month + 2);
        if (actual.season != expected
            || actual.label.empty()
            || actual.first_month != expected_first_month
            || actual.last_month != expected_last_month)
        {
            throw std::invalid_argument{"Calendar season labels and ranges must be valid, fixed, ordered, and contiguous"};
        }
        for (std::size_t previous = 0; previous < index; ++previous)
        {
            if (seasons[previous].label == actual.label)
            {
                throw std::invalid_argument{"Duplicate calendar season label"};
            }
        }
    }

    if (ticks_per_day() != 5'184'000)
    {
        throw std::invalid_argument{"Eldoria calendar day must contain 5,184,000 ticks"};
    }
}

std::uint64_t WorldCalendarDefinition::ticks_per_day() const
{
    std::uint64_t ticks = ticks_per_second;
    for (const std::uint32_t factor : {60U, 60U, 24U})
    {
        if (ticks > std::numeric_limits<std::uint64_t>::max() / factor)
        {
            throw std::overflow_error{"Calendar ticks-per-day overflow"};
        }
        ticks *= factor;
    }
    return ticks;
}

WorldCalendarDefinition load_world_calendar_definition(std::istream& input)
{
    WorldCalendarDefinition definition;
    bool header_seen = false;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line))
    {
        ++line_number;
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line.empty() || line.front() == '#')
        {
            continue;
        }

        const auto fields = split_fields(line);
        const auto fail_line = [line_number](const char* message) {
            throw std::invalid_argument{
                "Calendar asset line " + std::to_string(line_number) + ": " + message};
        };

        if (fields[0] == "ELDORIA_CALENDAR")
        {
            if (header_seen || fields.size() != 8 || fields[1] != "2")
            {
                fail_line("invalid or duplicate calendar header or unsupported format version");
            }
            header_seen = true;
            definition.id = std::string{fields[2]};
            definition.version = parse_integer<std::uint32_t>(fields[3], "version");
            definition.ticks_per_second = parse_integer<std::uint32_t>(fields[4], "ticks-per-second");
            definition.seconds_per_minute = parse_integer<std::uint32_t>(fields[5], "seconds-per-minute");
            definition.minutes_per_hour = parse_integer<std::uint32_t>(fields[6], "minutes-per-hour");
            definition.hours_per_day = parse_integer<std::uint32_t>(fields[7], "hours-per-day");
        }
        else if (fields[0] == "SEASON")
        {
            if (!header_seen || fields.size() != 5)
            {
                fail_line("season record must contain a semantic id, display label, and month range");
            }
            const auto first_month = parse_integer<std::uint32_t>(fields[3], "season first month");
            const auto last_month = parse_integer<std::uint32_t>(fields[4], "season last month");
            if (first_month > std::numeric_limits<std::uint8_t>::max()
                || last_month > std::numeric_limits<std::uint8_t>::max())
            {
                fail_line("season month index is out of range");
            }
            definition.seasons.push_back({
                parse_season(fields[1]),
                std::string{fields[2]},
                static_cast<std::uint8_t>(first_month),
                static_cast<std::uint8_t>(last_month)
            });
        }
        else if (fields[0] == "DAY_NAMES")
        {
            if (!header_seen || !definition.day_names.empty() || fields.size() != 31)
            {
                fail_line("day-name record must define exactly 30 names once");
            }
            definition.day_names.reserve(30);
            for (std::size_t index = 1; index < fields.size(); ++index)
            {
                definition.day_names.emplace_back(fields[index]);
            }
        }
        else if (fields[0] == "MONTH")
        {
            if (!header_seen || fields.size() != 2)
            {
                fail_line("month record must contain exactly one month name");
            }
            definition.months.push_back({std::string{fields[1]}});
        }
        else
        {
            fail_line("unknown calendar record type");
        }
    }

    if (!input.eof() && input.fail())
    {
        throw std::invalid_argument{"Failed while reading calendar asset"};
    }
    if (!header_seen)
    {
        throw std::invalid_argument{"Calendar asset has no header"};
    }

    definition.validate();
    return definition;
}

WorldCalendar::WorldCalendar(
    const WorldCalendarDefinition& definition,
    WorldCalendarEpoch epoch)
    : definition_{definition}, epoch_{epoch}
{
    definition_.validate();
    check_epoch(definition_, epoch_);
}

WorldCalendarDate WorldCalendar::date_at(core::time::WorldTick tick) const
{
    core::time::WorldTick elapsed{};
    if (!core::time::try_subtract(tick, epoch_.start_tick, elapsed))
    {
        throw std::invalid_argument{"Tick precedes calendar epoch"};
    }

    const auto ticks_per_day = definition_.ticks_per_day();
    const auto epoch_time = time_ticks(definition_, epoch_);
    const auto days_elapsed = elapsed / ticks_per_day;
    const auto remainder = elapsed % ticks_per_day;
    const auto combined = epoch_time + remainder;
    const auto day_carry = combined / ticks_per_day;
    const auto time_of_day = combined % ticks_per_day;

    const auto start_day_of_year =
        (std::uint64_t{epoch_.month} - 1) * 30 + std::uint64_t{epoch_.day} - 1;
    const auto total_days = days_elapsed + start_day_of_year + day_carry;
    const auto year_add = total_days / 360;
    const auto day_of_year = total_days % 360;

    if (year_add > std::numeric_limits<std::uint64_t>::max() - epoch_.year)
    {
        throw std::overflow_error{"Calendar year overflow"};
    }

    const auto month_index = day_of_year / 30;
    const auto day_index = day_of_year % 30;
    const std::uint64_t ticks_per_hour = 3600ULL * definition_.ticks_per_second;
    const std::uint64_t ticks_per_minute = 60ULL * definition_.ticks_per_second;
    const auto hour = time_of_day / ticks_per_hour;
    const auto after_hour = time_of_day % ticks_per_hour;
    const auto minute = after_hour / ticks_per_minute;
    const auto after_minute = after_hour % ticks_per_minute;
    const auto second = after_minute / definition_.ticks_per_second;
    const auto subsecond_tick = after_minute % definition_.ticks_per_second;

    const auto& season_definition =
        definition_.seasons[static_cast<std::size_t>(month_index / 3)];
    const auto season = season_definition.season;
    const auto& month = definition_.months[static_cast<std::size_t>(month_index)];

    return {
        epoch_.year + year_add,
        static_cast<std::uint16_t>(day_of_year + 1),
        static_cast<std::uint8_t>(month_index + 1),
        static_cast<std::uint8_t>(day_index + 1),
        static_cast<std::uint8_t>(hour),
        static_cast<std::uint8_t>(minute),
        static_cast<std::uint8_t>(second),
        static_cast<std::uint8_t>(subsecond_tick),
        season,
        month.name,
        definition_.day_names[static_cast<std::size_t>(day_index)],
        season_definition.label
    };
}

WorldCalendarEpoch make_procedural_calendar_epoch(
    const WorldCalendarDefinition& definition,
    std::uint64_t world_seed,
    std::string_view stable_instance_key,
    ProceduralCalendarStartRange year_range,
    core::time::WorldTick start_tick)
{
    definition.validate();
    if (stable_instance_key.empty() || year_range.minimum_year == 0
        || year_range.maximum_year < year_range.minimum_year)
    {
        throw std::invalid_argument{"Invalid procedural calendar inputs"};
    }

    const auto base = mix(world_seed ^ key_hash(stable_instance_key));
    const auto year_span = year_range.maximum_year - year_range.minimum_year + 1;
    const auto year = year_range.minimum_year + mix(base) % year_span;
    const auto day_of_year = mix(base ^ 0xA0761D6478BD642FULL) % 360;
    const auto time_of_day = mix(base ^ 0xE7037ED1A0B428DBULL) % definition.ticks_per_day();

    const auto ticks_per_hour = 3600ULL * definition.ticks_per_second;
    const auto ticks_per_minute = 60ULL * definition.ticks_per_second;
    const auto hour = time_of_day / ticks_per_hour;
    const auto after_hour = time_of_day % ticks_per_hour;
    const auto minute = after_hour / ticks_per_minute;
    const auto after_minute = after_hour % ticks_per_minute;
    const auto second = after_minute / definition.ticks_per_second;
    const auto subsecond_tick = after_minute % definition.ticks_per_second;

    return {
        start_tick,
        year,
        static_cast<std::uint8_t>(day_of_year / 30 + 1),
        static_cast<std::uint8_t>(day_of_year % 30 + 1),
        static_cast<std::uint8_t>(hour),
        static_cast<std::uint8_t>(minute),
        static_cast<std::uint8_t>(second),
        static_cast<std::uint8_t>(subsecond_tick)
    };
}

} // namespace eldoria::simulation
