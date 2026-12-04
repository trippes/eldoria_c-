#include "eldoria/ecology/ecology_state.hpp"
#include <catch2/catch_test_macros.hpp>
using namespace eldoria::ecology;
TEST_CASE("Ecology state validates canonical macro-owned records")
{
    EcologyState s{};
    s.macro_columns = 4;
    s.macro_rows = 3;
    s.plants.push_back({2U, PlantSpeciesId{11U}, 400000U, 250000U, 120U, 0U, 0U, 1000U});
    s.populations.push_back({PopulationId{7U}, 3U, AnimalSpeciesId{19U}, 20U, 40U, 0U, 0U, 0U, 0U});
    REQUIRE(validate_ecology_state(s));
    CHECK(ecology_state_hash(s) == ecology_state_hash(s));
}
TEST_CASE("Ecology state rejects out-of-grid and over-capacity records")
{
    EcologyState s{};
    s.macro_columns = 2;
    s.macro_rows = 2;
    s.plants.push_back({4U, PlantSpeciesId{1U}, 1U, 1U, 1U, 0U, 0U, 0U});
    CHECK_FALSE(validate_ecology_state(s));
    s.plants.clear();
    s.populations.push_back({PopulationId{1U}, 0U, AnimalSpeciesId{2U}, 9U, 8U, 0U, 0U, 0U, 0U});
    CHECK_FALSE(validate_ecology_state(s));
}
TEST_CASE("Canonical ecology hash reflects meaningful state changes")
{
    EcologyState a{};
    a.macro_columns = 2;
    a.macro_rows = 2;
    EcologyState b = a;
    b.last_processed_day = 1U;
    CHECK(ecology_state_hash(a) != ecology_state_hash(b));
}
