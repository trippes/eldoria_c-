#include "eldoria/simulation/deterministic_event_order.hpp"
#include "eldoria/simulation/deterministic_rng.hpp"
#include "eldoria/simulation/deterministic_state_hash.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include "eldoria/simulation/world_clock.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{

using namespace std::chrono_literals;
using namespace eldoria::simulation;
using eldoria::core::time::WorldTick;

TEST_CASE("System execution order is independent of registration order")
{
    const auto register_pair = [](bool reverse)
    {
        SimulationPipeline pipeline;
        std::vector<std::string> execution;

        const auto alpha = [&execution](const TickContext&)
        {
            execution.emplace_back("alpha");
            return PipelineOperationResult::success();
        };
        const auto beta = [&execution](const TickContext&)
        {
            execution.emplace_back("beta");
            return PipelineOperationResult::success();
        };

        if (reverse)
        {
            pipeline.register_system(
                {"test.beta", TickPhase::actors_and_continuous_simulation, 10},
                beta);
            pipeline.register_system(
                {"test.alpha", TickPhase::actors_and_continuous_simulation, 10},
                alpha);
        }
        else
        {
            pipeline.register_system(
                {"test.alpha", TickPhase::actors_and_continuous_simulation, 10},
                alpha);
            pipeline.register_system(
                {"test.beta", TickPhase::actors_and_continuous_simulation, 10},
                beta);
        }

        const auto result = pipeline.execute_tick(TickContext{0, 1, SimulationStep{1}});
        REQUIRE(result.succeeded());
        return std::pair{pipeline.registered_system_order(), execution};
    };

    const auto forward = register_pair(false);
    const auto reverse = register_pair(true);

    REQUIRE(forward.first == reverse.first);
    const std::vector<std::string> expected_trace{"alpha", "beta"};
    REQUIRE(forward.second == expected_trace);
    REQUIRE(reverse.second == forward.second);
}

TEST_CASE("System ordering uses phase, ascending priority, then stable ID")
{
    SimulationPipeline pipeline;
    const auto noop = [](const TickContext&)
    {
        return PipelineOperationResult::success();
    };

    pipeline.register_system({"z-last", TickPhase::due_events, 0}, noop);
    pipeline.register_system({"low-priority", TickPhase::due_events, -5}, noop);
    pipeline.register_system({"a-first", TickPhase::due_events, 0}, noop);
    pipeline.register_system({"input", TickPhase::input_command_boundary, 100}, noop);

    const auto order = pipeline.registered_system_order();
    REQUIRE(order.size() == 4);
    REQUIRE(order[0].id == "input");
    REQUIRE(order[1].id == "low-priority");
    REQUIRE(order[2].id == "a-first");
    REQUIRE(order[3].id == "z-last");
}

TEST_CASE("Duplicate system IDs are rejected across all phases")
{
    SimulationPipeline pipeline;
    const auto noop = [](const TickContext&)
    {
        return PipelineOperationResult::success();
    };

    pipeline.register_system({"same.system", TickPhase::due_events, 0}, noop);
    REQUIRE_THROWS_AS(
        pipeline.register_system(
            {"same.system", TickPhase::actions_and_activities, 0},
            noop),
        std::logic_error);
    REQUIRE(pipeline.registered_system_order().size() == 1);
}

TEST_CASE("Invalid system identifiers and empty callbacks are rejected")
{
    SimulationPipeline pipeline;
    const auto noop = [](const TickContext&)
    {
        return PipelineOperationResult::success();
    };

    REQUIRE_THROWS_AS(
        pipeline.register_system({"bad id", TickPhase::due_events, 0}, noop),
        std::invalid_argument);
    REQUIRE_THROWS_AS(
        pipeline.register_system(
            {"empty.callback", TickPhase::due_events, 0},
            SimulationSystemCallback{}),
        std::invalid_argument);
    REQUIRE(pipeline.registered_system_order().empty());
}

TEST_CASE("System callback failure preserves the runtime tick commit boundary")
{
    WorldClock clock;
    SimulationPipeline pipeline;
    pipeline.register_system(
        {"test.failure", TickPhase::actors_and_continuous_simulation, 0},
        [](const TickContext&)
        {
            return PipelineOperationResult::failure("controlled failure");
        });
    SimulationRuntime runtime{clock, pipeline};

    static_cast<void>(runtime.accumulate_elapsed(1s));
    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE_FALSE(runtime.is_faulted());
}

TEST_CASE("Event order key sorts by tick, priority, and stable sequence")
{
    std::vector<EventOrderKey> keys{
        {8, 0, 2},
        {7, 5, 9},
        {7, -1, 8},
        {7, -1, 3},
        {7, 0, 1}
    };

    sort_event_order_keys(keys);

    const std::vector<EventOrderKey> expected{
        {7, -1, 3},
        {7, -1, 8},
        {7, 0, 1},
        {7, 5, 9},
        {8, 0, 2}
    };
    REQUIRE(keys == expected);
}

TEST_CASE("Event order is independent of input collection order")
{
    std::vector<EventOrderKey> first{
        {10, 2, 4}, {10, 1, 9}, {9, 5, 1}, {10, 1, 2}
    };
    auto second = first;
    std::reverse(second.begin(), second.end());

    sort_event_order_keys(first);
    sort_event_order_keys(second);

    REQUIRE(first == second);
}

TEST_CASE("Duplicate complete event order keys are rejected")
{
    const std::array keys{
        EventOrderKey{12, 3, 44},
        EventOrderKey{12, 3, 44}
    };

    REQUIRE_THROWS_AS(
        validate_unique_event_order_keys(keys),
        std::invalid_argument);
}

TEST_CASE("Equal stable sequence generator starts produce equal sequences")
{
    StableSequenceGenerator first{700};
    StableSequenceGenerator second{700};

    for (int index = 0; index < 100; ++index)
    {
        REQUIRE(first.next() == second.next());
    }
}

TEST_CASE("Stable sequence is monotonic and refuses uint64 overflow")
{
    StableSequenceGenerator sequence{std::numeric_limits<std::uint64_t>::max() - 1};

    REQUIRE(sequence.next() == std::numeric_limits<std::uint64_t>::max() - 1);
    REQUIRE(sequence.next() == std::numeric_limits<std::uint64_t>::max());
    REQUIRE_FALSE(sequence.next().has_value());
    REQUIRE(sequence.exhausted());
}

TEST_CASE("PCG32 v1 produces the documented sequence for a fixed seed and stream")
{
    DeterministicRng rng{42, 54};

    constexpr std::array<std::uint32_t, 6> expected{
        0xa15c02b7U,
        0x7b47f409U,
        0xba1d3330U,
        0x83d2f293U,
        0xbfa4784bU,
        0xcbed606eU
    };

    for (const auto value : expected)
    {
        REQUIRE(rng.next_u32() == value);
    }
}

TEST_CASE("Equal RNG seed and stream reproduce the same sequence")
{
    DeterministicRng first{0x123456789abcdef0ULL, 17};
    DeterministicRng second{0x123456789abcdef0ULL, 17};

    for (int index = 0; index < 256; ++index)
    {
        REQUIRE(first.next_u32() == second.next_u32());
    }
}

TEST_CASE("Different initial seeds produce distinct initial sequences")
{
    DeterministicRng first{12345, 7};
    DeterministicRng second{12346, 7};

    REQUIRE(first.next_u32() != second.next_u32());
}

TEST_CASE("Distinct RNG stream IDs produce distinct initial sequences")
{
    DeterministicRng first{12345, 1};
    DeterministicRng second{12345, 2};

    REQUIRE(first.next_u32() != second.next_u32());
}

TEST_CASE("RNG continuation state restores the exact next output")
{
    DeterministicRng original{987654321, 31};
    for (int index = 0; index < 19; ++index)
    {
        static_cast<void>(original.next_u32());
    }

    const auto saved = original.state();
    auto restored = DeterministicRng::from_state(saved);

    for (int index = 0; index < 100; ++index)
    {
        REQUIRE(original.next_u32() == restored.next_u32());
    }
}

TEST_CASE("Invalid RNG continuation state and stream configuration fail explicitly")
{
    REQUIRE_THROWS_AS(
        DeterministicRng::from_state({123, 2}),
        std::invalid_argument);
    REQUIRE_THROWS_AS(
        (DeterministicRng{1, std::numeric_limits<std::uint64_t>::max()}),
        std::invalid_argument);
    REQUIRE_THROWS_AS(
        DeterministicRng{1}.bounded(0),
        std::invalid_argument);
}

TEST_CASE("Bounded RNG output remains within the requested half-open range")
{
    DeterministicRng rng{55, 4};
    for (int index = 0; index < 1000; ++index)
    {
        REQUIRE(rng.bounded(7) < 7);
    }
}

TEST_CASE("State hasher is stable and changes when a covered field changes")
{
    DeterministicStateHasher first;
    first.append_u64("world.tick", 120);
    first.append_i32("region.temperature", -15);
    first.append_string("world.id", "eldoria-test");

    DeterministicStateHasher second;
    second.append_u64("world.tick", 120);
    second.append_i32("region.temperature", -15);
    second.append_string("world.id", "eldoria-test");

    DeterministicStateHasher changed;
    changed.append_u64("world.tick", 121);
    changed.append_i32("region.temperature", -15);
    changed.append_string("world.id", "eldoria-test");

    REQUIRE(first.finish() == second.finish());
    REQUIRE(first.finish() != changed.finish());
}

TEST_CASE("State hasher encodes integers canonically and preserves field order")
{
    DeterministicStateHasher little_endian;
    little_endian.append_u32("value", 0x01020304U);

    DeterministicStateHasher different_value;
    different_value.append_u32("value", 0x04030201U);

    DeterministicStateHasher reversed_fields;
    reversed_fields.append_u32("second", 2);
    reversed_fields.append_u32("first", 1);

    DeterministicStateHasher forward_fields;
    forward_fields.append_u32("first", 1);
    forward_fields.append_u32("second", 2);

    REQUIRE(little_endian.finish() == 0x107077e548392a21ULL);
    REQUIRE(little_endian.finish() != different_value.finish());
    REQUIRE(reversed_fields.finish() != forward_fields.finish());
}

TEST_CASE("Unordered container insertion order does not affect canonical state digest")
{
    const auto digest_map = [](const std::unordered_map<std::string, std::uint64_t>& values)
    {
        std::vector<std::pair<std::string, std::uint64_t>> ordered{
            values.begin(), values.end()
        };
        std::sort(
            ordered.begin(),
            ordered.end(),
            [](const auto& left, const auto& right)
            {
                return left.first < right.first;
            });

        DeterministicStateHasher hasher;
        for (const auto& [key, value] : ordered)
        {
            hasher.append_u64(key, value);
        }
        return hasher.finish();
    };

    std::unordered_map<std::string, std::uint64_t> first;
    first.emplace("gamma", 3);
    first.emplace("alpha", 1);
    first.emplace("beta", 2);

    std::unordered_map<std::string, std::uint64_t> second;
    second.emplace("beta", 2);
    second.emplace("gamma", 3);
    second.emplace("alpha", 1);

    REQUIRE(digest_map(first) == digest_map(second));
}

struct ReplayResult final
{
    std::vector<std::string> system_trace;
    std::vector<EventOrderKey> event_order;
    std::vector<std::uint32_t> random_values;
    std::vector<WorldTick> tick_progression;
    WorldTick final_tick{0};
    std::uint64_t state_digest{0};
};

[[nodiscard]] ReplayResult run_deterministic_replay(bool reverse_registration)
{
    WorldClock clock;
    SimulationPipeline pipeline;
    std::uint64_t simulated_value{0};
    std::vector<std::string> system_trace;
    std::vector<std::uint32_t> random_values;
    std::vector<WorldTick> tick_progression;
    DeterministicRng rng{0xdecafbad12345678ULL, 23};

    const auto register_alpha = [&]
    {
        pipeline.register_system(
            {"replay.alpha", TickPhase::actors_and_continuous_simulation, 0},
            [&](const TickContext& context)
            {
                system_trace.emplace_back("replay.alpha");
                tick_progression.push_back(context.target_tick);
                const auto value = rng.next_u32();
                random_values.push_back(value);
                simulated_value = simulated_value * 1099511628211ULL + value;
                return PipelineOperationResult::success();
            });
    };
    const auto register_beta = [&]
    {
        pipeline.register_system(
            {"replay.beta", TickPhase::actors_and_continuous_simulation, 0},
            [&](const TickContext&)
            {
                system_trace.emplace_back("replay.beta");
                const auto value = rng.next_u32();
                random_values.push_back(value);
                simulated_value = simulated_value * 1099511628211ULL + value;
                return PipelineOperationResult::success();
            });
    };

    if (reverse_registration)
    {
        register_beta();
        register_alpha();
    }
    else
    {
        register_alpha();
        register_beta();
    }

    std::vector<EventOrderKey> events{
        {3, 2, 5}, {2, 0, 1}, {3, -1, 8}, {3, 2, 2}
    };
    if (reverse_registration)
    {
        std::reverse(events.begin(), events.end());
    }
    sort_event_order_keys(events);

    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(100ms));
    while (runtime.step_one_tick())
    {
    }

    DeterministicStateHasher hasher;
    hasher.append_u64("world.tick", clock.now());
    hasher.append_u64("replay.value", simulated_value);
    for (const auto tick : tick_progression)
    {
        hasher.append_u64("tick.progression", tick);
    }
    for (const auto value : random_values)
    {
        hasher.append_u32("rng.output", value);
    }
    for (const auto& event : events)
    {
        hasher.append_u64("event.tick", event.scheduled_tick);
        hasher.append_i32("event.priority", event.priority);
        hasher.append_u64("event.sequence", event.stable_sequence);
    }

    return {
        std::move(system_trace),
        std::move(events),
        std::move(random_values),
        std::move(tick_progression),
        clock.now(),
        hasher.finish()
    };
}

TEST_CASE("Independent deterministic replays produce identical observable results")
{
    const auto first = run_deterministic_replay(false);
    const auto second = run_deterministic_replay(true);

    REQUIRE(first.system_trace == second.system_trace);
    REQUIRE(first.event_order == second.event_order);
    REQUIRE(first.random_values == second.random_values);
    REQUIRE(first.tick_progression == second.tick_progression);
    const std::vector<WorldTick> expected_tick_progression{1, 2, 3, 4, 5, 6};
    REQUIRE(first.tick_progression == expected_tick_progression);
    REQUIRE(first.final_tick == second.final_tick);
    REQUIRE(first.final_tick == 6);
    REQUIRE(first.state_digest == second.state_digest);
}

} // namespace
