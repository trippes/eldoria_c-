#include "eldoria/ecology/ecology_generation.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <utility>
using namespace eldoria::ecology;
namespace generation = eldoria::generation;
TEST_CASE("Initial ecology generation rejects mismatched climate and geography")
{
    generation::MacroGeography g{};
    generation::ClimateBiomes c{};
    CHECK_FALSE(generate_initial_ecology(g, c));
}
