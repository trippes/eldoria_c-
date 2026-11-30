#include "eldoria/simulation/simulation_scheduler.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <limits>
#include <stdexcept>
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
TEST_CASE("Past scheduling and event ID and sequence overflow are rejected") {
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
    const auto low = s.schedule(8, 5, "event.test", {}, 7);
    const auto high_first = s.schedule(8, -2, "event.test", {}, 7);
    const auto high_second = s.schedule(8, -2, "event.test", {}, 7);
    s.begin_tick(8);
    s.enter_phase(EventSchedulingPhase::due_events);
    const auto events = s.take_due_events();
    REQUIRE(events.size() == 3);
    REQUIRE(events[0].id == high_first);
    REQUIRE(events[1].id == high_second);
    REQUIRE(events[2].id == low);
    REQUIRE(s.state(high_first) == ScheduledEventState::claimed);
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
TEST_CASE("Due phase events are deferred to post phase even with higher priority") {
    SimulationScheduler s;
    const auto one = s.schedule(10, 5, "event.test", {}, 9);
    const auto two = s.schedule(10, 10, "event.test", {}, 9);
    const auto three = s.schedule(10, 15, "event.test", {}, 9);
    s.begin_tick(10);
    s.enter_phase(EventSchedulingPhase::due_events);
    const auto due = s.take_due_events();
    REQUIRE(due.size() == 3);
    REQUIRE(due[0].id == one);
    REQUIRE(due[1].id == two);
    REQUIRE(due[2].id == three);
    const auto generated = s.schedule(10, -100, "event.test", {}, 10);
    REQUIRE(s.take_due_events().empty());
    s.complete(one);
    s.complete(two);
    s.complete(three);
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
    const std::vector<std::uint64_t> expected{2, 1};
    REQUIRE(seen == expected);
}
