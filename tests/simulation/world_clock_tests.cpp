#include "eldoria/simulation/world_clock.hpp"
#include "eldoria/core/time/world_tick.hpp"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using eldoria::simulation::WorldClock;
using eldoria::core::time::WorldTick;

TEST_CASE("WorldTick uses an unsigned 64-bit integer")
{
    STATIC_REQUIRE(std::is_same_v<WorldTick, std::uint64_t>);
}

TEST_CASE("World tick rate is 60 ticks per real-time second")
{
    STATIC_REQUIRE(eldoria::core::time::ticks_per_real_second == 60);
}

TEST_CASE("WorldClock starts at tick zero by default")
{
    const WorldClock clock;

    REQUIRE(clock.now() == 0);
}

TEST_CASE("WorldClock can be initialized from a saved tick")
{
    constexpr WorldTick saved_tick = 42'000;
    const WorldClock clock{saved_tick};

    REQUIRE(clock.now() == saved_tick);
}
