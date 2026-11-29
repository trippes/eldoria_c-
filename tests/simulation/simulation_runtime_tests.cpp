#include "eldoria/core/time/world_clock.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <limits>
#include <stdexcept>

using eldoria::core::time::WorldClock;
using eldoria::core::time::WorldTick;
using eldoria::simulation::SimulationRuntime;
using namespace std::chrono_literals;

TEST_CASE("One real-time second produces exactly 60 pending world ticks")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE(runtime.accumulate_elapsed(1s) == 60);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("One real-time minute produces exactly 3600 pending world ticks")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE(runtime.accumulate_elapsed(60s) == 3'600);
    REQUIRE(runtime.pending_ticks() == 3'600);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("Each simulation step advances the world clock by exactly one tick")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    static_cast<void>(runtime.accumulate_elapsed(1s));

    for (WorldTick expected_tick = 1; expected_tick <= 60; ++expected_tick)
    {
        REQUIRE(runtime.step_one_tick());
        REQUIRE(clock.now() == expected_tick);
    }

    REQUIRE_FALSE(runtime.step_one_tick());
    REQUIRE(runtime.pending_ticks() == 0);
}

TEST_CASE("Fractional elapsed time is carried between updates")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    for (int update = 0; update < 100; ++update)
    {
        static_cast<void>(runtime.accumulate_elapsed(10ms));
    }

    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("Tick production is independent of elapsed-time partitioning")
{
    WorldClock one_chunk_clock;
    SimulationRuntime one_chunk_runtime{one_chunk_clock};
    static_cast<void>(one_chunk_runtime.accumulate_elapsed(1s));

    WorldClock many_chunks_clock;
    SimulationRuntime many_chunks_runtime{many_chunks_clock};
    for (int update = 0; update < 60; ++update)
    {
        static_cast<void>(many_chunks_runtime.accumulate_elapsed(
            std::chrono::nanoseconds{16'666'666}));
    }
    static_cast<void>(many_chunks_runtime.accumulate_elapsed(40ns));

    REQUIRE(many_chunks_runtime.pending_ticks() ==
        one_chunk_runtime.pending_ticks());
}

TEST_CASE("Paused runtime ignores elapsed time and does not execute pending ticks")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    static_cast<void>(runtime.accumulate_elapsed(1s));
    runtime.set_paused(true);

    REQUIRE(runtime.is_paused());
    REQUIRE(runtime.accumulate_elapsed(10s) == 0);
    REQUIRE_FALSE(runtime.step_one_tick());
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(clock.now() == 0);

    runtime.set_paused(false);
    REQUIRE_FALSE(runtime.is_paused());
    REQUIRE(runtime.step_one_tick());
    REQUIRE(runtime.pending_ticks() == 59);
    REQUIRE(clock.now() == 1);
}

TEST_CASE("Negative elapsed time is rejected")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE_THROWS_AS(runtime.accumulate_elapsed(-1ns), std::invalid_argument);
    REQUIRE(runtime.pending_ticks() == 0);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("World clock overflow is rejected without consuming a pending tick")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    WorldClock clock{max_tick};
    SimulationRuntime runtime{clock};

    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::overflow_error);
    REQUIRE(clock.now() == max_tick);
    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("Pending tick overflow is rejected without changing the accumulator")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    WorldClock clock;
    SimulationRuntime runtime{clock};

    static_cast<void>(runtime.accumulate_elapsed(
        std::chrono::nanoseconds{std::numeric_limits<std::int64_t>::max()}));

    const auto pending_before = runtime.pending_ticks();
    REQUIRE_THROWS_AS(runtime.accumulate_elapsed(1s), std::overflow_error);
    REQUIRE(runtime.pending_ticks() == pending_before);
}
