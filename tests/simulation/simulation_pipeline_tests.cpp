#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include "eldoria/simulation/world_clock.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

using namespace eldoria::simulation;
using eldoria::core::time::WorldTick;

class RecordingPipeline final : public SimulationPipeline
{
public:
    PipelineOperationResult execute_phase(
        TickPhase phase,
        const TickContext& context) override
    {
        phases.push_back(phase);
        contexts.push_back(context);

        if (failing_phase.has_value() && *failing_phase == phase)
        {
            return PipelineOperationResult::failure("injected phase failure");
        }

        return PipelineOperationResult::success();
    }

    PipelineOperationResult commit_tick(const TickContext& context) override
    {
        ++commit_count;
        committed_contexts.push_back(context);

        if (fail_commit)
        {
            return PipelineOperationResult::failure("injected commit failure");
        }

        return PipelineOperationResult::success();
    }

    std::vector<TickPhase> phases;
    std::vector<TickContext> contexts;
    std::vector<TickContext> committed_contexts;
    std::optional<TickPhase> failing_phase;
    std::size_t commit_count{0};
    bool fail_commit{false};
};

constexpr std::array<TickPhase, 7> expected_phase_order{
    TickPhase::input_command_boundary,
    TickPhase::due_events,
    TickPhase::world_state_transitions,
    TickPhase::actors_and_continuous_simulation,
    TickPhase::actions_and_activities,
    TickPhase::post_simulation_events,
    TickPhase::validation_and_commit
};

} // namespace

using namespace std::chrono_literals;

TEST_CASE("A runtime without pending ticks does not call the pipeline")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};

    REQUIRE_FALSE(runtime.step_one_tick());
    REQUIRE(pipeline.phases.empty());
    REQUIRE(pipeline.commit_count == 0);
    REQUIRE(runtime.pending_ticks() == 0);
}

TEST_CASE("A paused runtime does not call the pipeline")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    runtime.set_paused(true);

    REQUIRE_FALSE(runtime.step_one_tick());
    REQUIRE(pipeline.phases.empty());
    REQUIRE(pipeline.commit_count == 0);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("A successful pipeline commit advances the clock and consumes one pending tick")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE(runtime.step_one_tick());
    REQUIRE(clock.now() == 1);
    REQUIRE(runtime.pending_ticks() == 59);
    REQUIRE(pipeline.commit_count == 1);
}

TEST_CASE("A phase failure preserves the world clock and pending tick")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    pipeline.failing_phase = TickPhase::actors_and_continuous_simulation;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE_FALSE(runtime.is_faulted());
    REQUIRE(pipeline.commit_count == 0);
}

TEST_CASE("The pipeline receives the previous and target world ticks")
{
    WorldClock clock{41};
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE(runtime.step_one_tick());
    REQUIRE_FALSE(pipeline.contexts.empty());
    REQUIRE(pipeline.contexts.front().previous_tick == 41);
    REQUIRE(pipeline.contexts.front().target_tick == 42);
    REQUIRE(pipeline.contexts.front().fixed_step.count() == 1);
}

TEST_CASE("Pipeline phases execute in the architecture-defined order")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE(runtime.step_one_tick());
    REQUIRE(pipeline.phases == std::vector<TickPhase>(
        expected_phase_order.begin(), expected_phase_order.end()));
}

TEST_CASE("A tick is committed exactly once")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE(runtime.step_one_tick());
    REQUIRE(pipeline.commit_count == 1);
    REQUIRE(pipeline.committed_contexts.size() == 1);
    REQUIRE(clock.now() == 1);
}

TEST_CASE("WorldTick maximum is rejected before the pipeline is called")
{
    constexpr auto maximum = std::numeric_limits<WorldTick>::max();
    WorldClock clock{maximum};
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::overflow_error);
    REQUIRE(clock.now() == maximum);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(pipeline.phases.empty());
    REQUIRE(pipeline.commit_count == 0);
}

TEST_CASE("Multiple pending ticks execute sequentially")
{
    WorldClock clock{7};
    RecordingPipeline pipeline;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(50ms));

    REQUIRE(runtime.pending_ticks() == 3);
    REQUIRE(runtime.step_one_tick());
    REQUIRE(clock.now() == 8);
    REQUIRE(runtime.pending_ticks() == 2);
    REQUIRE(runtime.step_one_tick());
    REQUIRE(clock.now() == 9);
    REQUIRE(runtime.pending_ticks() == 1);
    REQUIRE(runtime.step_one_tick());
    REQUIRE(clock.now() == 10);
    REQUIRE(runtime.pending_ticks() == 0);
    REQUIRE_FALSE(runtime.step_one_tick());
    REQUIRE(pipeline.commit_count == 3);
    REQUIRE(pipeline.committed_contexts[0].previous_tick == 7);
    REQUIRE(pipeline.committed_contexts[1].previous_tick == 8);
    REQUIRE(pipeline.committed_contexts[2].previous_tick == 9);
}

TEST_CASE("A commit failure puts the runtime in fail-stop state")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    pipeline.fail_commit = true;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(runtime.is_faulted());
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 60);
    REQUIRE(pipeline.commit_count == 1);

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::logic_error);
    REQUIRE_THROWS_AS(runtime.accumulate_elapsed(1s), std::logic_error);
    REQUIRE(pipeline.commit_count == 1);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("A phase failure never reaches commit")
{
    WorldClock clock;
    RecordingPipeline pipeline;
    pipeline.failing_phase = TickPhase::due_events;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(pipeline.commit_count == 0);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 60);
}
