#include "eldoria/generation/climate_precipitation.hpp"

#include <catch2/catch_test_macros.hpp>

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
