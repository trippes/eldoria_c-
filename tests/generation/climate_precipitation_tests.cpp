#include "eldoria/generation/climate_precipitation.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <utility>

using namespace eldoria::generation;

namespace {
MacroGeography make_precip_geography(bool sea = true) {
    MacroGeography g{};
    g.world_id = eldoria::world::WorldId{1U};
    g.world_bounds = {{0,0},{8,4}};
    g.columns=8U; g.rows=4U; g.seed=42U;
    g.continents={{eldoria::world::ContinentId{1U}, sea ? 31U : 32U,g.world_bounds}};
    g.samples.resize(32U);
    for (auto& s:g.samples) {
        s.landmass_id=1U; s.continent_id=eldoria::world::ContinentId{1U};
        s.elevation=0; s.landmass_kind=LandmassKind::major;
        s.drainage_terminal=DrainageTerminal::boundary_outlet; s.basin_id=1U; s.is_land=true;
    }
    if(sea) { g.samples[0]=MacroGeographySample{}; g.samples[0].elevation=-1; }
    return g;
}
GenerationContext make_precip_context(const MacroGeography& g) {
    GenerationConfiguration c{GenerationSeed{g.seed},{g.world_id,g.world_bounds,{1,1}},
        current_configuration_schema_version,"eldoria.test.precipitation",{1,0,0}};
    return GenerationContext{c};
}
}
TEST_CASE("Seasonal precipitation is repeatable, sea cells are zero, and bounded") {
    auto g=make_precip_geography();
    ClimateConfig c{};
    c.precipitation_variation_amplitude_milli=0U;
    for(auto& season:c.seasons) season.prevailing_wind=WindDirection::east;
    auto geo=generate_climate_geographic_fields(g,c); REQUIRE(geo);
    auto a=make_precip_context(g); auto b=make_precip_context(g);
    auto first=generate_seasonal_precipitation_fields(g,c,geo.value(),a);
    auto second=generate_seasonal_precipitation_fields(g,c,geo.value(),b);
    REQUIRE(first); REQUIRE(second); REQUIRE(first.value()==second.value());
    for(std::size_t s=0;s<climate_season_count;++s) {
        REQUIRE(first.value()[0][s]==0U);
        REQUIRE(first.value()[1][s]>0U);
        for(const auto& cell:first.value()) REQUIRE(cell[s]<=c.maximum_precipitation_milli);
    }
}
TEST_CASE("A world without ocean moisture sources produces no precipitation") {
    auto g=make_precip_geography(false);
    ClimateConfig c{}; c.precipitation_variation_amplitude_milli=0U;
    auto geo=generate_climate_geographic_fields(g,c); REQUIRE(geo);
    auto context=make_precip_context(g);
    auto result=generate_seasonal_precipitation_fields(g,c,geo.value(),context);
    REQUIRE(result);
    for(const auto& cell:result.value()) for(auto p:cell) REQUIRE(p==0U);
}

TEST_CASE("Prevailing wind transports ocean moisture directionally") {
    auto g=make_precip_geography();
    ClimateConfig c{};
    c.ocean_moisture_milli=10000U;
    // Only cells reached by transported ocean moisture should receive precipitation.
    c.distance_moisture_loss_milli=c.ocean_moisture_milli;
    c.wind_moisture_transport_ppm=1000000U;
    c.rain_shadow_retention_ppm=1000000U;
    c.orographic_lift_numerator=0U;
    c.precipitation_variation_amplitude_milli=0U;
    for(auto& season:c.seasons) season.prevailing_wind=WindDirection::east;
    auto geo=generate_climate_geographic_fields(g,c); REQUIRE(geo);
    auto context=make_precip_context(g);
    auto east=generate_seasonal_precipitation_fields(g,c,geo.value(),context);
    REQUIRE(east);
    // Ocean source at (0,0): eastward flow carries moisture into the land row.
    REQUIRE(east.value()[1][0] > 0U);
    REQUIRE(east.value()[2][0] > 0U);
    REQUIRE(east.value()[3][0] > 0U);

    for(auto& season:c.seasons) season.prevailing_wind=WindDirection::west;
    auto reverse_context=make_precip_context(g);
    auto west=generate_seasonal_precipitation_fields(g,c,geo.value(),reverse_context);
    REQUIRE(west);
    // Reversing the wind prevents the upwind ocean source from reaching cell (1,0).
    REQUIRE(west.value()[1][0] == 0U);
}

TEST_CASE("Mountain barriers reduce transported moisture on the leeward side") {
    auto flat = make_precip_geography();
    auto mountain = flat;
    mountain.samples[2].elevation = 1000;
    mountain.samples[2].is_mountain = true;
    mountain.samples[2].mountain_belt_id = 1U;

    ClimateConfig configuration{};
    configuration.ocean_moisture_milli = 10000U;
    configuration.distance_moisture_loss_milli = 10000U;
    configuration.wind_moisture_transport_ppm = 1000000U;
    configuration.rain_shadow_retention_ppm = 200000U;
    configuration.orographic_lift_numerator = 0U;
    configuration.precipitation_variation_amplitude_milli = 0U;
    for (auto& season : configuration.seasons)
        season.prevailing_wind = WindDirection::east;

    auto flat_geo = generate_climate_geographic_fields(flat, configuration);
    auto mountain_geo = generate_climate_geographic_fields(mountain, configuration);
    REQUIRE(flat_geo);
    REQUIRE(mountain_geo);
    auto flat_context = make_precip_context(flat);
    auto mountain_context = make_precip_context(mountain);
    auto flat_precipitation = generate_seasonal_precipitation_fields(
        flat, configuration, flat_geo.value(), flat_context);
    auto mountain_precipitation = generate_seasonal_precipitation_fields(
        mountain, configuration, mountain_geo.value(), mountain_context);
    REQUIRE(flat_precipitation);
    REQUIRE(mountain_precipitation);

    // The windward sample is unchanged; moisture is reduced only after crossing the ridge.
    REQUIRE(mountain_precipitation.value()[1][0] ==
        flat_precipitation.value()[1][0]);
    REQUIRE(mountain_precipitation.value()[2][0] ==
        flat_precipitation.value()[2][0]);
    REQUIRE(mountain_precipitation.value()[3][0] <
        flat_precipitation.value()[3][0]);
    REQUIRE(mountain_precipitation.value()[4][0] <
        flat_precipitation.value()[4][0]);
}

TEST_CASE("Orographic uplift increases precipitation on rising terrain") {
    auto flat = make_precip_geography();
    auto mountain = flat;
    mountain.samples[1].elevation = 1000;
    ClimateConfig configuration{};
    configuration.precipitation_variation_amplitude_milli = 0U;
    configuration.orographic_lift_numerator = 100U;
    configuration.orographic_lift_denominator = 1U;
    for (auto& season : configuration.seasons)
        season.prevailing_wind = WindDirection::east;

    auto flat_geo = generate_climate_geographic_fields(flat, configuration);
    auto mountain_geo = generate_climate_geographic_fields(mountain, configuration);
    REQUIRE(flat_geo);
    REQUIRE(mountain_geo);
    auto flat_context = make_precip_context(flat);
    auto mountain_context = make_precip_context(mountain);
    auto flat_precipitation = generate_seasonal_precipitation_fields(
        flat, configuration, flat_geo.value(), flat_context);
    auto mountain_precipitation = generate_seasonal_precipitation_fields(
        mountain, configuration, mountain_geo.value(), mountain_context);
    REQUIRE(flat_precipitation);
    REQUIRE(mountain_precipitation);
    REQUIRE(mountain_precipitation.value()[1][0] >
        flat_precipitation.value()[1][0]);
}


TEST_CASE("Ocean distance reduces local moisture deterministically") {
    auto geography = make_precip_geography();
    ClimateConfig configuration{};
    configuration.ocean_moisture_milli = 10000U;
    configuration.distance_moisture_loss_milli = 2000U;
    configuration.wind_moisture_transport_ppm = 0U;
    configuration.precipitation_variation_amplitude_milli = 0U;
    for (auto& season : configuration.seasons)
        season.prevailing_wind = WindDirection::calm;

    auto fields = generate_climate_geographic_fields(geography, configuration);
    REQUIRE(fields);
    auto context = make_precip_context(geography);
    auto precipitation = generate_seasonal_precipitation_fields(
        geography, configuration, fields.value(), context);
    REQUIRE(precipitation);

    // On the ocean's row, land cells are one, two, and three four-neighbour
    // steps from the source. Local moisture therefore decreases by 2000 per step.
    REQUIRE(precipitation.value()[1][0] > precipitation.value()[2][0]);
    REQUIRE(precipitation.value()[2][0] > precipitation.value()[3][0]);
}

TEST_CASE("All eight prevailing wind directions transport moisture downwind") {
    const auto make_central_ocean_geography = [] {
        auto geography = make_precip_geography();
        // Move the existing sea sample rather than mutating land/sea flags in
        // place, preserving all landmass, mountain and drainage metadata.
        std::swap(geography.samples[0], geography.samples[11]);

        // The moved land sample may extend its continent's half-open envelope.
        for (auto& continent : geography.continents) {
            bool found = false;
            eldoria::world::GridBounds envelope{};
            for (std::size_t index = 0; index < geography.samples.size(); ++index) {
                if (geography.samples[index].continent_id != continent.id) continue;
                const auto bounds = geography.sample_bounds(
                    static_cast<std::uint32_t>(index % geography.columns),
                    static_cast<std::uint32_t>(index / geography.columns));
                REQUIRE(bounds);
                if (!found) {
                    envelope = bounds.value();
                    found = true;
                } else {
                    envelope.min.x = std::min(envelope.min.x, bounds.value().min.x);
                    envelope.min.y = std::min(envelope.min.y, bounds.value().min.y);
                    envelope.max.x = std::max(envelope.max.x, bounds.value().max.x);
                    envelope.max.y = std::max(envelope.max.y, bounds.value().max.y);
                }
            }
            REQUIRE(found);
            continent.bounds = envelope;
        }
        return geography;
    };
    struct DirectionCase final {
        WindDirection direction;
        int dx;
        int dy;
    };
    const DirectionCase directions[] = {
        {WindDirection::north, 0, -1},
        {WindDirection::northeast, 1, -1},
        {WindDirection::east, 1, 0},
        {WindDirection::southeast, 1, 1},
        {WindDirection::south, 0, 1},
        {WindDirection::southwest, -1, 1},
        {WindDirection::west, -1, 0},
        {WindDirection::northwest, -1, -1},
    };

    for (const auto& direction : directions) {
        auto geography = make_central_ocean_geography();
        ClimateConfig configuration{};
        configuration.ocean_moisture_milli = 10000U;
        configuration.distance_moisture_loss_milli = 10000U;
        configuration.wind_moisture_transport_ppm = 1000000U;
        configuration.rain_shadow_retention_ppm = 1000000U;
        configuration.orographic_lift_numerator = 0U;
        configuration.precipitation_variation_amplitude_milli = 0U;
        for (auto& season : configuration.seasons)
            season.prevailing_wind = direction.direction;

        auto geographic_fields = generate_climate_geographic_fields(
            geography, configuration);
        REQUIRE(geographic_fields);
        auto context = make_precip_context(geography);
        auto precipitation = generate_seasonal_precipitation_fields(
            geography, configuration, geographic_fields.value(), context);
        REQUIRE(precipitation);

        const auto target_x = static_cast<std::size_t>(3 + direction.dx);
        const auto target_y = static_cast<std::size_t>(1 + direction.dy);
        const auto target_index = target_y * 8U + target_x;
        CAPTURE(static_cast<int>(direction.direction));
        REQUIRE(precipitation.value()[target_index][0] > 0U);
    }
}

TEST_CASE("Seasonal prevailing winds are independent and precipitation RNG is isolated") {
    auto geography = make_precip_geography();
    ClimateConfig configuration{};
    configuration.ocean_moisture_milli = 10000U;
    configuration.distance_moisture_loss_milli = 10000U;
    configuration.wind_moisture_transport_ppm = 1000000U;
    configuration.rain_shadow_retention_ppm = 1000000U;
    configuration.orographic_lift_numerator = 0U;
    configuration.precipitation_variation_amplitude_milli = 500U;
    configuration.seasons[0].prevailing_wind = WindDirection::east;
    configuration.seasons[1].prevailing_wind = WindDirection::west;
    configuration.seasons[2].prevailing_wind = WindDirection::calm;
    configuration.seasons[3].prevailing_wind = WindDirection::north;

    auto geographic_fields = generate_climate_geographic_fields(
        geography, configuration);
    REQUIRE(geographic_fields);

    auto context_with_temperature = make_precip_context(geography);
    const auto temperatures = generate_seasonal_temperature_fields(
        geography, configuration, geographic_fields.value(), context_with_temperature);
    REQUIRE(temperatures);
    auto precipitation_after_temperature = generate_seasonal_precipitation_fields(
        geography, configuration, geographic_fields.value(), context_with_temperature);
    REQUIRE(precipitation_after_temperature);

    auto precipitation_only_context = make_precip_context(geography);
    auto precipitation_only = generate_seasonal_precipitation_fields(
        geography, configuration, geographic_fields.value(), precipitation_only_context);
    REQUIRE(precipitation_only);

    REQUIRE(precipitation_after_temperature.value() == precipitation_only.value());
    REQUIRE(precipitation_only.value()[1][0] > 0U);
    REQUIRE(precipitation_only.value()[1][1] == 0U);
    REQUIRE(precipitation_only.value()[1][2] == 0U);
    REQUIRE(precipitation_only.value()[1][3] == 0U);
}

TEST_CASE("Prevailing wind does not wrap moisture across macro world edges") {
    auto geography = make_precip_geography();
    ClimateConfig configuration{};
    configuration.ocean_moisture_milli = 10000U;
    configuration.distance_moisture_loss_milli = 10000U;
    configuration.wind_moisture_transport_ppm = 1000000U;
    configuration.rain_shadow_retention_ppm = 1000000U;
    configuration.orographic_lift_numerator = 0U;
    configuration.precipitation_variation_amplitude_milli = 0U;
    for (auto& season : configuration.seasons)
        season.prevailing_wind = WindDirection::west;

    auto geographic_fields = generate_climate_geographic_fields(
        geography, configuration);
    REQUIRE(geographic_fields);
    auto context = make_precip_context(geography);
    auto precipitation = generate_seasonal_precipitation_fields(
        geography, configuration, geographic_fields.value(), context);
    REQUIRE(precipitation);

    // The ocean source at the west edge flows out of the finite grid; it must
    // not re-enter at the east edge through toroidal wraparound.
    for (std::size_t season = 0; season < climate_season_count; ++season)
        REQUIRE(precipitation.value()[7U][season] == 0U);
}

