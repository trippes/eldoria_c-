#include "eldoria/simulation/simulation_scheduler.hpp"
#include "eldoria/simulation/deterministic_state_hash.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>
using namespace eldoria::simulation;

TEST_CASE("Event IDs and stable sequence are independent") {
    SimulationScheduler scheduler;
    const auto a = scheduler.schedule(4, 0, "world.spawn", {}, 0);
    const auto b = scheduler.schedule(4, 0, "world.spawn", {}, 0);
    REQUIRE(a.value != b.value);
    REQUIRE(scheduler.contains(a));
    REQUIRE(scheduler.contains(b));
}
TEST_CASE("Past scheduling and event ID overflow are rejected") {
    SimulationScheduler scheduler;
    REQUIRE_THROWS_AS(scheduler.schedule(1, 0, "event.test", {}, 2), std::invalid_argument);
    SimulationScheduler last_id{std::numeric_limits<std::uint64_t>::max(), 0};
    REQUIRE(last_id.schedule(1, 0, "event.test", {}, 0).value
        == std::numeric_limits<std::uint64_t>::max());
    REQUIRE_THROWS_AS(last_id.schedule(1, 0, "event.test", {}, 0), std::overflow_error);
    SimulationScheduler last_sequence{1, std::numeric_limits<std::uint64_t>::max()};
    static_cast<void>(last_sequence.schedule(1, 0, "event.test", {}, 0));
    REQUIRE_THROWS_AS(last_sequence.schedule(1, 0, "event.test", {}, 0), std::overflow_error);
}
TEST_CASE("Due events sort by tick, priority, then stable sequence") {
    SimulationScheduler s;
    const auto late = s.schedule(8, 5, "event.test", {}, 7);
    const auto first = s.schedule(8, -2, "event.test", {}, 7);
    const auto second = s.schedule(8, -2, "event.test", {}, 7);
    s.begin_tick(8);
    s.enter_phase(EventSchedulingPhase::due_events);
    const auto events = s.take_due_events();
    REQUIRE(events.size() == 3);
    REQUIRE(events[0].id == first);
    REQUIRE(events[1].id == second);
    REQUIRE(events[2].id == late);
    REQUIRE(s.state(first) == ScheduledEventState::claimed);
}
TEST_CASE("Cancellation only removes pending events") {
    SimulationScheduler s;
    const auto id = s.schedule(3, 0, "event.test", {}, 0);
    REQUIRE(s.cancel(id));
    REQUIRE_FALSE(s.contains(id));
    const auto claimed = s.schedule(3, 0, "event.test", {}, 0);
    s.begin_tick(3);
    s.enter_phase(EventSchedulingPhase::due_events);
    static_cast<void>(s.take_due_events());
    REQUIRE_FALSE(s.cancel(claimed));
}
TEST_CASE("Same-tick events created during due phase are deferred to post phase") {
    SimulationScheduler s;
    const auto first = s.schedule(10, 5, "event.test", {}, 9);
    s.begin_tick(10);
    s.enter_phase(EventSchedulingPhase::due_events);
    REQUIRE(s.take_due_events().size() == 1);
    const auto generated = s.schedule(10, -100, "event.test", {}, 10);
    REQUIRE(s.take_due_events().empty());
    s.complete(first);
    s.enter_phase(EventSchedulingPhase::post_simulation_events);
    const auto post = s.take_due_events();
    REQUIRE(post.size() == 1);
    REQUIRE(post.front().id == generated);
    s.complete(generated);
    s.enter_phase(EventSchedulingPhase::validation_and_commit);
    REQUIRE_NOTHROW(s.finish_tick());
}
TEST_CASE("Post phase rejects same-tick scheduling but accepts future events") {
    SimulationScheduler s;
    s.begin_tick(12);
    s.enter_phase(EventSchedulingPhase::due_events);
    s.enter_phase(EventSchedulingPhase::post_simulation_events);
    REQUIRE_THROWS_AS(s.schedule(12, 0, "event.test", {}, 12), std::logic_error);
    REQUIRE(s.contains(s.schedule(13, 0, "event.test", {}, 12)));
    REQUIRE_THROWS_AS(s.schedule(11, 0, "event.test", {}, 12), std::invalid_argument);
}
TEST_CASE("A scheduler copy restores the complete pre-tick event state") {
    SimulationScheduler s;
    const auto id = s.schedule(5, 0, "event.test", {}, 4);
    const auto checkpoint = s;
    s.begin_tick(5);
    s.enter_phase(EventSchedulingPhase::due_events);
    static_cast<void>(s.take_due_events());
    s.complete(id);
    s = checkpoint;
    REQUIRE(s.state(id) == ScheduledEventState::pending);
}
TEST_CASE("Uncompleted due events prevent tick completion") {
    SimulationScheduler s;
    static_cast<void>(s.schedule(5, 0, "event.test", {}, 4));
    s.begin_tick(5);
    s.enter_phase(EventSchedulingPhase::due_events);
    static_cast<void>(s.take_due_events());
    s.release_claims();
    s.enter_phase(EventSchedulingPhase::world_state_transitions);
    s.enter_phase(EventSchedulingPhase::actors_and_continuous_simulation);
    s.enter_phase(EventSchedulingPhase::actions_and_activities);
    s.enter_phase(EventSchedulingPhase::post_simulation_events);
    s.enter_phase(EventSchedulingPhase::validation_and_commit);
    REQUIRE_THROWS_AS(s.finish_tick(), std::logic_error);
}
TEST_CASE("Handler registry rejects duplicate types and dispatches supplied order") {
    EventHandlerRegistry registry;
    std::vector<std::uint64_t> seen;
    registry.register_handler("event.test", [&seen](const TickContext&, const EventRecord& event) {
        seen.push_back(event.id.value);
        return PipelineOperationResult::success();
    });
    REQUIRE_THROWS_AS(registry.register_handler("event.test",
        [](const TickContext&, const EventRecord&) { return PipelineOperationResult::success(); }),
        std::logic_error);
    TickContext context{0, 1};
    std::vector<EventRecord> events{
        {EventId{2}, EventOrderKey{1, 0, 1}, "event.test", {}},
        {EventId{1}, EventOrderKey{1, 0, 0}, "event.test", {}}
    };
    REQUIRE(registry.dispatch(context, events).succeeded);
    REQUIRE(seen == std::vector<std::uint64_t>{2, 1});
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
        const auto pending = scheduler.pending_events();
        hasher.append_u64("pending_event_count", pending.size());
        for (const auto& event : pending)
        {
            hasher.append_u64("pending_event_id", event.id.value);
            hasher.append_u64("pending_scheduled_tick", event.order.scheduled_tick);
            hasher.append_i32("pending_priority", event.order.priority);
            hasher.append_u64("pending_sequence", event.order.stable_sequence);
            hasher.append_string("pending_event_type", event.event_type);
            hasher.append_u32("pending_payload_version", event.payload.schema_version);
            const std::string_view payload_bytes{
                event.payload.bytes.empty()
                    ? ""
                    : reinterpret_cast<const char*>(event.payload.bytes.data()),
                event.payload.bytes.size()};
            hasher.append_string("pending_payload_bytes", payload_bytes);
        }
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
    REQUIRE_THROWS_AS(scheduler.schedule(1, 0, "event.test", {}, 1), std::invalid_argument);
}

TEST_CASE("Pending event snapshots expose canonical immutable value order")
{
    SimulationScheduler scheduler;
    const auto late = scheduler.schedule(8, 5, "event.test", {}, 0);
    const auto first = scheduler.schedule(7, 0, "event.test", {}, 0);
    const auto second = scheduler.schedule(7, 0, "event.test", {}, 0);
    const auto pending = scheduler.pending_events();
    REQUIRE(pending.size() == 3);
    REQUIRE(pending[0].id == first);
    REQUIRE(pending[1].id == second);
    REQUIRE(pending[2].id == late);
}


TEST_CASE("Scheduler continuation snapshots restore pending events and identity counters")
{
    SimulationScheduler source;
    const auto first = source.schedule(12, -3, "world.spawn", EventPayload{1, {std::byte{0x21}}}, 0);
    static_cast<void>(source.schedule(15, 2, "world.despawn", {}, 0));
    const auto snapshot = source.snapshot();
    SimulationScheduler restored;
    restored.restore_snapshot(snapshot);
    REQUIRE(restored.pending_events().size() == 2);
    REQUIRE(restored.pending_events().front().id == first);
    const auto next = restored.schedule(18, 0, "world.spawn", {}, 0);
    REQUIRE(next.value > snapshot.pending_events.back().id.value);
}

TEST_CASE("Scheduler refuses continuation snapshots during an active tick")
{
    SimulationScheduler scheduler;
    scheduler.begin_tick(1);
    REQUIRE_THROWS_AS(scheduler.snapshot(), std::logic_error);
}
