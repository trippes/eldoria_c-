#include "eldoria/core/time/monotonic_clock.hpp"
#include "eldoria/simulation/world_clock.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <limits>
#include <stdexcept>

namespace eldoria::simulation
{

struct SimulationRuntimeTestAccess final
{
    static void set_pending_state(
        SimulationRuntime& runtime,
        core::time::WorldTick pending_ticks,
        std::uint64_t fractional_tick_numerator) noexcept
    {
        runtime.pending_ticks_ = pending_ticks;
        runtime.fractional_tick_numerator_ = fractional_tick_numerator;
    }

    [[nodiscard]] static core::time::WorldTick pending_ticks(
        const SimulationRuntime& runtime) noexcept
    {
        return runtime.pending_ticks_;
    }

    [[nodiscard]] static std::uint64_t fractional_tick_numerator(
        const SimulationRuntime& runtime) noexcept
    {
        return runtime.fractional_tick_numerator_;
    }
};

} // namespace eldoria::simulation

namespace
{

class FakeMonotonicClock final : public eldoria::core::time::MonotonicClock
{
public:
    [[nodiscard]] std::uint64_t now_nanoseconds() noexcept override
    {
        return current_time_;
    }

    void set_time(std::uint64_t time) noexcept
    {
        current_time_ = time;
    }

private:
    std::uint64_t current_time_{0};
};

} // namespace

using eldoria::simulation::WorldClock;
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


TEST_CASE("Monotonic clock sampling establishes a baseline before accumulating time")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    real_time.set_time(5'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 0);
    REQUIRE(runtime.pending_ticks() == 0);

    real_time.set_time(6'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 60);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("Monotonic clock sampling preserves fractional tick time")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    static_cast<void>(runtime.accumulate_from_monotonic_clock());

    for (int sample = 1; sample <= 100; ++sample)
    {
        real_time.set_time(static_cast<std::uint64_t>(sample) * 10'000'000ULL);
        static_cast<void>(runtime.accumulate_from_monotonic_clock());
    }

    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("Pause and resume reset the monotonic sampling baseline")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    static_cast<void>(runtime.accumulate_from_monotonic_clock());
    real_time.set_time(1'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 60);

    runtime.set_paused(true);
    real_time.set_time(11'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 0);
    REQUIRE(runtime.pending_ticks() == 60);

    runtime.set_paused(false);
    real_time.set_time(12'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 60);
    REQUIRE(runtime.pending_ticks() == 120);
}

TEST_CASE("A backwards monotonic clock sample is rejected")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    real_time.set_time(2'000'000'000ULL);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());

    real_time.set_time(1'000'000'000ULL);
    REQUIRE_THROWS_AS(
        runtime.accumulate_from_monotonic_clock(),
        std::logic_error);
    REQUIRE(runtime.pending_ticks() == 0);
}

TEST_CASE("Sampling without an attached monotonic clock is rejected")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};

    REQUIRE_THROWS_AS(
        runtime.accumulate_from_monotonic_clock(),
        std::logic_error);
}

TEST_CASE("Monotonic sampling is independent of sample partitioning")
{
    WorldClock single_sample_clock;
    FakeMonotonicClock single_sample_source;
    SimulationRuntime single_sample_runtime{
        single_sample_clock,
        single_sample_source};
    static_cast<void>(single_sample_runtime.accumulate_from_monotonic_clock());
    single_sample_source.set_time(1'000'000'000ULL);
    static_cast<void>(single_sample_runtime.accumulate_from_monotonic_clock());

    WorldClock partitioned_clock;
    FakeMonotonicClock partitioned_source;
    SimulationRuntime partitioned_runtime{
        partitioned_clock,
        partitioned_source};
    static_cast<void>(partitioned_runtime.accumulate_from_monotonic_clock());

    for (std::uint64_t sample = 1; sample <= 60; ++sample)
    {
        partitioned_source.set_time(sample * 16'666'666ULL);
        static_cast<void>(partitioned_runtime.accumulate_from_monotonic_clock());
    }
    partitioned_source.set_time(1'000'000'000ULL);
    static_cast<void>(partitioned_runtime.accumulate_from_monotonic_clock());

    REQUIRE(partitioned_runtime.pending_ticks() ==
        single_sample_runtime.pending_ticks());
    REQUIRE(partitioned_runtime.pending_ticks() == 60);
}

TEST_CASE("Pausing preserves elapsed time up to the pause transition")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    static_cast<void>(runtime.accumulate_from_monotonic_clock());
    real_time.set_time(500'000'000ULL);
    runtime.set_paused(true);

    REQUIRE(runtime.pending_ticks() == 30);

    real_time.set_time(10'500'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 0);
    REQUIRE(runtime.pending_ticks() == 30);
}


TEST_CASE("WorldTick checked addition accepts zero at the maximum")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    WorldTick result{17};

    REQUIRE(eldoria::core::time::try_add(max_tick, 0, result));
    REQUIRE(result == max_tick);
}

TEST_CASE("WorldTick checked addition rejects overflow without changing output")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    WorldTick result{17};

    REQUIRE_FALSE(eldoria::core::time::try_add(max_tick, 1, result));
    REQUIRE(result == 17);
}

TEST_CASE("WorldTick checked subtraction rejects unsigned underflow")
{
    WorldTick result{23};

    REQUIRE_FALSE(eldoria::core::time::try_subtract(0, 1, result));
    REQUIRE(result == 23);
    REQUIRE(eldoria::core::time::try_subtract(23, 23, result));
    REQUIRE(result == 0);
}

TEST_CASE("WorldTick checked multiplication rejects overflow without changing output")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    WorldTick result{31};

    REQUIRE_FALSE(eldoria::core::time::try_multiply(max_tick, 2, result));
    REQUIRE(result == 31);
    REQUIRE(eldoria::core::time::try_multiply(max_tick, 1, result));
    REQUIRE(result == max_tick);
}

TEST_CASE("Pending tick overflow preserves runtime pending and fractional state")
{
    constexpr auto max_tick = std::numeric_limits<WorldTick>::max();
    constexpr auto initial_pending = max_tick - 5;
    constexpr std::uint64_t initial_fractional_numerator = 123;

    WorldClock clock;
    SimulationRuntime runtime{clock};
    eldoria::simulation::SimulationRuntimeTestAccess::set_pending_state(
        runtime,
        initial_pending,
        initial_fractional_numerator);

    REQUIRE_THROWS_AS(
        runtime.accumulate_elapsed(100ms),
        std::overflow_error);
    REQUIRE(runtime.pending_ticks() == initial_pending);
    REQUIRE(
        eldoria::simulation::SimulationRuntimeTestAccess::pending_ticks(runtime)
        == initial_pending);
    REQUIRE(
        eldoria::simulation::SimulationRuntimeTestAccess::fractional_tick_numerator(runtime)
        == initial_fractional_numerator);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("Maximum nanosecond duration is converted without intermediate overflow")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};
    constexpr auto elapsed = std::chrono::nanoseconds::max();
    constexpr auto ns_per_second = std::uint64_t{1'000'000'000};
    constexpr auto count = static_cast<std::uint64_t>(elapsed.count());
    constexpr auto expected =
        (count / ns_per_second) * eldoria::core::time::ticks_per_real_second
        + ((count % ns_per_second) * eldoria::core::time::ticks_per_real_second)
            / ns_per_second;

    REQUIRE(runtime.accumulate_elapsed(elapsed) == expected);
    REQUIRE(runtime.pending_ticks() == expected);
}

TEST_CASE("A chrono-range monotonic sample failure preserves baseline and can recover")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    real_time.set_time(0);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());

    real_time.set_time(std::numeric_limits<std::uint64_t>::max());
    REQUIRE_THROWS_AS(
        runtime.accumulate_from_monotonic_clock(),
        std::overflow_error);
    REQUIRE(runtime.pending_ticks() == 0);

    real_time.set_time(1'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 60);
    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("A backwards monotonic sample preserves baseline and can recover")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    real_time.set_time(2'000'000'000ULL);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());

    real_time.set_time(1'000'000'000ULL);
    REQUIRE_THROWS_AS(
        runtime.accumulate_from_monotonic_clock(),
        std::logic_error);
    REQUIRE(runtime.pending_ticks() == 0);

    real_time.set_time(3'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 60);
    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("Pause and resume preserve fractional remainder and ignore pause duration")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};

    real_time.set_time(0);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());

    real_time.set_time(25'000'000ULL);
    runtime.set_paused(true);
    REQUIRE(runtime.pending_ticks() == 1);

    real_time.set_time(100'025'000'000ULL);
    runtime.set_paused(false);
    REQUIRE(runtime.pending_ticks() == 1);

    real_time.set_time(100'033'333'334ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 1);
    REQUIRE(runtime.pending_ticks() == 2);

    for (int transition = 0; transition < 5; ++transition)
    {
        runtime.set_paused(true);
        real_time.set_time(real_time.now_nanoseconds() + 10'000'000'000ULL);
        runtime.set_paused(false);
    }

    REQUIRE(runtime.pending_ticks() == 2);
}


TEST_CASE("Runtime continuation restore preserves carry and resets monotonic baseline")
{
    WorldClock clock;
    FakeMonotonicClock real_time;
    SimulationRuntime runtime{clock, real_time};
    real_time.set_time(5'000'000'000ULL);
    runtime.restore_state({17, 250'000'000ULL, false, false, {}});
    REQUIRE(runtime.pending_ticks() == 17);
    REQUIRE(real_time.now_nanoseconds() == 5'000'000'000ULL);
    real_time.set_time(5'500'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 30);
    REQUIRE(runtime.pending_ticks() == 47);
}

TEST_CASE("Faulted runtime continuation cannot be restored to healthy")
{
    WorldClock clock;
    SimulationRuntime runtime{clock};
    runtime.restore_state({0, 0, false, true, "commit failure"});
    REQUIRE(runtime.is_faulted());
    REQUIRE(runtime.fault_message() == "commit failure");
    REQUIRE_THROWS_AS(runtime.restore_state({0, 0, false, false, {}}), std::logic_error);
    REQUIRE(runtime.is_faulted());
}
