#include "eldoria/core/time/world_clock.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>

using eldoria::core::time::WorldClock;
using eldoria::core::time::WorldTick;
using eldoria::simulation::SimulationRuntime;
using namespace std::chrono_literals;

TEST_CASE("One real-time second produces exactly 60 world ticks")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE(runtime.advance_elapsed(1s) == 60);
    REQUIRE(clock.now() == 60);
}

TEST_CASE("One real-time minute produces exactly 3600 world ticks")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE(runtime.advance_elapsed(60s) == 3'600);
    REQUIRE(clock.now() == 3'600);
}

TEST_CASE("Fractional elapsed time is carried between updates")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    for (int update = 0; update < 100; ++update)
    {
        static_cast<void>(runtime.advance_elapsed(10ms));
    }

    REQUIRE(clock.now() == 60);
}

TEST_CASE("Tick production is independent of elapsed-time partitioning")
{
    WorldClock one_chunk_clock;
    SimulationRuntime one_chunk_runtime{one_chunk_clock};
    static_cast<void>(one_chunk_runtime.advance_elapsed(1s));

    WorldClock many_chunks_clock;
    SimulationRuntime many_chunks_runtime{many_chunks_clock};
    for (int update = 0; update < 60; ++update)
    {
        static_cast<void>(many_chunks_runtime.advance_elapsed(
            std::chrono::nanoseconds{16'666'666}));
    }
    static_cast<void>(many_chunks_runtime.advance_elapsed(40ns));

    REQUIRE(many_chunks_clock.now() == one_chunk_clock.now());
}

TEST_CASE("Paused runtime ignores elapsed time without accruing it")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    runtime.set_paused(true);
    REQUIRE(runtime.is_paused());
    REQUIRE(runtime.advance_elapsed(10s) == 0);
    REQUIRE(clock.now() == 0);

    runtime.set_paused(false);
    REQUIRE_FALSE(runtime.is_paused());
    REQUIRE(runtime.advance_elapsed(1s) == 60);
    REQUIRE(clock.now() == 60);
}

TEST_CASE("Negative elapsed time is rejected")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE_THROWS_AS(runtime.advance_elapsed(-1ns), std::invalid_argument);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("World tick overflow is rejected without partial state changes")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    WorldClock clock{max_tick - 59};
    SimulationRuntime runtime{clock};

    REQUIRE_THROWS_AS(runtime.advance_elapsed(1s), std::overflow_error);
    REQUIRE(clock.now() == max_tick - 59);

    // A failed update must not consume its fractional accumulator either.
    WorldClock fractional_clock;
    SimulationRuntime fractional_runtime{fractional_clock};
    static_cast<void>(fractional_runtime.advance_elapsed(10ms));
    fractional_runtime.set_paused(true);
    REQUIRE(fractional_runtime.advance_elapsed(1s) == 0);
    fractional_runtime.set_paused(false);
    REQUIRE(fractional_runtime.advance_elapsed(990ms) == 59);
    REQUIRE(fractional_clock.now() == 60);
}
