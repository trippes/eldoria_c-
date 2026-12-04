#include "eldoria/generation/macro_geography.hpp"
#include <catch2/catch_test_macros.hpp>
using namespace eldoria::generation;
TEST_CASE("Macro ecology neighbors are cardinal, row-major and do not wrap")
{
    MacroGeography g{};
    g.columns = 3;
    g.rows = 2;
    g.samples.resize(6);
    auto center = macro_sample_neighbors(g, 1U, 0U);
    REQUIRE(center);
    CHECK(center.value()[0] == std::nullopt);
    CHECK(center.value()[1] == 2U);
    CHECK(center.value()[2] == 4U);
    CHECK(center.value()[3] == 0U);
    auto corner = macro_sample_neighbors(g, 0U, 0U);
    REQUIRE(corner);
    CHECK(corner.value()[0] == std::nullopt);
    CHECK(corner.value()[1] == 1U);
    CHECK(corner.value()[2] == 3U);
    CHECK(corner.value()[3] == std::nullopt);
    CHECK_FALSE(macro_sample_neighbors(g, 3U, 0U));
}
TEST_CASE("Macro neighbor lookup rejects malformed sample storage")
{
    MacroGeography g{};
    g.columns = 2;
    g.rows = 2;
    g.samples.resize(3);
    CHECK_FALSE(macro_sample_neighbors(g, 0U, 0U));
}
