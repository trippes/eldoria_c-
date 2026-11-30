#include "eldoria/simulation/scheduled_event_pipeline.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include "eldoria/simulation/world_clock.hpp"
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <vector>
using namespace eldoria::simulation;

TEST_CASE("Scheduled pipeline dispatches due and deferred post events in phase order")
{
    SimulationScheduler scheduler;
    const auto first = scheduler.schedule(1, 5, "world.change", {}, 0);
    static_cast<void>(scheduler.schedule(1, 10, "world.change", {}, 0));
    static_cast<void>(scheduler.schedule(1, 15, "world.change", {}, 0));
    EventHandlerRegistry handlers;
    std::vector<std::uint64_t> dispatched;
    bool generated = false;
    const auto first_id = first.value;
    handlers.register_handler("world.change",
        [&scheduler, &dispatched, &generated, first_id](const TickContext& context, const EventRecord& event)
        {
            dispatched.push_back(event.id.value);
            if (!generated && event.id.value == first_id)
            {
                generated = true;
                static_cast<void>(scheduler.schedule(
                    context.target_tick, -100, "world.change", {}, context.target_tick));
            }
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));
    REQUIRE(runtime.step_one_tick());
    REQUIRE(clock.now() == 1);
    REQUIRE(dispatched.size() == 4);
    REQUIRE(dispatched[0] == first.value);
    REQUIRE(dispatched[1] < dispatched[2]);
    REQUIRE(dispatched[3] > dispatched[2]);
    REQUIRE(scheduler.last_committed_tick() == 1);
}

TEST_CASE("A later phase failure rolls scheduler state back for retry")
{
    SimulationScheduler scheduler;
    const auto id = scheduler.schedule(1, 0, "world.change", {}, 0);
    EventHandlerRegistry handlers;
    int dispatch_count = 0;
    handlers.register_handler("world.change",
        [&dispatch_count](const TickContext&, const EventRecord&)
        {
            ++dispatch_count;
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    pipeline.register_system({"test.fail", TickPhase::world_state_transitions, 0},
        [](const TickContext&)
        {
            return PipelineOperationResult::failure("injected phase failure");
        });
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{33'333'334}));
    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(scheduler.state(id) == ScheduledEventState::pending);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 2);

    EventHandlerRegistry retry_handlers;
    retry_handlers.register_handler("world.change",
        [&dispatch_count](const TickContext&, const EventRecord&)
        {
            ++dispatch_count;
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline retry_pipeline{scheduler, retry_handlers};
    SimulationRuntime retry_runtime{clock, retry_pipeline};
    static_cast<void>(retry_runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));
    REQUIRE(retry_runtime.step_one_tick());
    REQUIRE(scheduler.state(id) == ScheduledEventState::completed);
    REQUIRE(dispatch_count == 2);
}

TEST_CASE("Commit failure preserves a pre-tick scheduler checkpoint and remains fail-stop")
{
    SimulationScheduler scheduler;
    const auto id = scheduler.schedule(1, 0, "world.change", {}, 0);
    EventHandlerRegistry handlers;
    handlers.register_handler("world.change",
        [](const TickContext&, const EventRecord&)
        {
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers,
        [](const TickContext&)
        {
            return PipelineOperationResult::failure("injected commit failure");
        }};
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));
    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(runtime.is_faulted());
    REQUIRE(clock.now() == 0);
    REQUIRE(scheduler.state(id) == ScheduledEventState::claimed);
    REQUIRE(pipeline.pre_tick_checkpoint().has_value());
    REQUIRE(pipeline.pre_tick_checkpoint()->state(id) == ScheduledEventState::pending);
    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::logic_error);
}


TEST_CASE("Same-tick events scheduled after the due phase are routed to post phase")
{
    SimulationScheduler scheduler;
    const auto id = scheduler.schedule(3, 0, "event.test", {}, 2);
    scheduler.begin_tick(3);
    scheduler.enter_phase(EventSchedulingPhase::due_events);
    const auto due = scheduler.take_due_events();
    REQUIRE(due.size() == 1);
    scheduler.complete(id);
    scheduler.enter_phase(EventSchedulingPhase::world_state_transitions);
    const auto generated = scheduler.schedule(3, -50, "event.test", {}, 3);
    scheduler.enter_phase(EventSchedulingPhase::post_simulation_events);
    const auto post = scheduler.take_due_events();
    REQUIRE(post.size() == 1);
    REQUIRE(post.front().id == generated);
}


TEST_CASE("Scheduler reports the next pending tick and supports explicit event retry")
{
    SimulationScheduler scheduler;
    const auto later = scheduler.schedule(9, 0, "event.test", {}, 0);
    const auto earlier = scheduler.schedule(4, 0, "event.test", {}, 0);
    REQUIRE(scheduler.next_scheduled_tick() == 4);
    REQUIRE(scheduler.cancel(earlier));
    REQUIRE(scheduler.next_scheduled_tick() == 9);

    scheduler.begin_tick(9);
    scheduler.enter_phase(EventSchedulingPhase::due_events);
    static_cast<void>(scheduler.take_due_events());
    scheduler.fail(later);
    REQUIRE(scheduler.state(later) == ScheduledEventState::pending);
}

TEST_CASE("Scheduler rejects stale caller ticks and repeated committed ticks")
{
    SimulationScheduler scheduler;
    scheduler.begin_tick(4);
    scheduler.enter_phase(EventSchedulingPhase::due_events);
    REQUIRE_THROWS_AS(scheduler.schedule(3, 0, "event.test", {}, 0), std::invalid_argument);
    scheduler.enter_phase(EventSchedulingPhase::world_state_transitions);
    scheduler.enter_phase(EventSchedulingPhase::actors_and_continuous_simulation);
    scheduler.enter_phase(EventSchedulingPhase::actions_and_activities);
    scheduler.enter_phase(EventSchedulingPhase::post_simulation_events);
    scheduler.enter_phase(EventSchedulingPhase::validation_and_commit);
    REQUIRE_NOTHROW(scheduler.finish_tick());
    REQUIRE_THROWS_AS(scheduler.begin_tick(4), std::invalid_argument);
}

TEST_CASE("Independent scheduler replays produce the same canonical event state hash")
{
    const auto replay_hash = []()
    {
        SimulationScheduler scheduler;
        static_cast<void>(scheduler.schedule(6, 4, "world.tick", {}, 5));
        static_cast<void>(scheduler.schedule(6, -1, "world.tick", {}, 5));
        static_cast<void>(scheduler.schedule(7, 0, "world.tick", {}, 5));
        scheduler.begin_tick(6);
        scheduler.enter_phase(EventSchedulingPhase::due_events);
        const auto due = scheduler.take_due_events();

        DeterministicStateHasher hasher;
        hasher.append_string("algorithm", DeterministicStateHasher::algorithm_version);
        for (const auto& event : due)
        {
            hasher.append_u64("event_id", event.id.value);
            hasher.append_u64("scheduled_tick", event.order.scheduled_tick);
            hasher.append_i32("priority", event.order.priority);
            hasher.append_u64("stable_sequence", event.order.stable_sequence);
            hasher.append_string("event_type", event.event_type);
            hasher.append_u32("payload_version", event.payload.schema_version);
            scheduler.complete(event.id);
        }
        scheduler.enter_phase(EventSchedulingPhase::world_state_transitions);
        scheduler.enter_phase(EventSchedulingPhase::actors_and_continuous_simulation);
        scheduler.enter_phase(EventSchedulingPhase::actions_and_activities);
        scheduler.enter_phase(EventSchedulingPhase::post_simulation_events);
        scheduler.enter_phase(EventSchedulingPhase::validation_and_commit);
        scheduler.finish_tick();
        hasher.append_u64("last_committed_tick", scheduler.last_committed_tick());
        return hasher.finish();
    };

    REQUIRE(replay_hash() == replay_hash());
}


TEST_CASE("Completed events cannot be completed twice or rescheduled into a committed tick")
{
    SimulationScheduler scheduler;
    const auto id = scheduler.schedule(1, 0, "event.test", {}, 0);
    scheduler.begin_tick(1);
    scheduler.enter_phase(EventSchedulingPhase::due_events);
    static_cast<void>(scheduler.take_due_events());
    scheduler.complete(id);
    REQUIRE_THROWS_AS(scheduler.complete(id), std::logic_error);
    scheduler.enter_phase(EventSchedulingPhase::world_state_transitions);
    scheduler.enter_phase(EventSchedulingPhase::actors_and_continuous_simulation);
    scheduler.enter_phase(EventSchedulingPhase::actions_and_activities);
    scheduler.enter_phase(EventSchedulingPhase::post_simulation_events);
    scheduler.enter_phase(EventSchedulingPhase::validation_and_commit);
    scheduler.finish_tick();
    REQUIRE_THROWS_AS(
        scheduler.schedule(1, 0, "event.test", {}, 1),
        std::invalid_argument);
}
