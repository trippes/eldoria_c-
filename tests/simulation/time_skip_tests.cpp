#include "eldoria/core/time/monotonic_clock.hpp"
#include "eldoria/simulation/deterministic_rng.hpp"
#include "eldoria/simulation/deterministic_state_hash.hpp"
#include "eldoria/simulation/time_skip_controller.hpp"
#include "eldoria/simulation/world_definition.hpp"
#include "eldoria/simulation/world_instance.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{

using namespace eldoria::simulation;
using eldoria::core::time::WorldTick;
using namespace std::chrono_literals;

class FakeMonotonicClock final : public eldoria::core::time::MonotonicClock
{
public:
    [[nodiscard]] std::uint64_t now_nanoseconds() noexcept override
    {
        return current_;
    }

    void set(std::uint64_t value) noexcept
    {
        current_ = value;
    }

private:
    std::uint64_t current_{0};
};

[[nodiscard]] WorldCalendarDefinition make_test_calendar()
{
    WorldCalendarDefinition definition;
    definition.id = "time-skip-test";
    definition.version = 1;
    for (std::uint32_t index = 0; index < 12; ++index)
    {
        definition.months.push_back(
            WorldCalendarMonth{"Month" + std::to_string(index + 1)});
    }
    for (std::uint32_t index = 0; index < 30; ++index)
    {
        definition.day_names.push_back("Day" + std::to_string(index + 1));
    }
    definition.seasons = {
        {WorldSeason::spring, "Spring", 1, 3},
        {WorldSeason::summer, "Summer", 4, 6},
        {WorldSeason::autumn, "Autumn", 7, 9},
        {WorldSeason::winter, "Winter", 10, 12}
    };
    return definition;
}

[[nodiscard]] EventPayload payload_with_byte(std::uint8_t value)
{
    return EventPayload{1, {static_cast<std::byte>(value)}};
}

TEST_CASE("Time-skip duration conversion uses exact 60 Hz integer arithmetic")
{
    const auto seconds = make_time_skip_request(7, 3, TimeSkipUnit::seconds);
    const auto minutes = make_time_skip_request(7, 2, TimeSkipUnit::minutes);
    const auto hours = make_time_skip_request(7, 4, TimeSkipUnit::hours);

    REQUIRE(seconds.expected_start_tick == 7);
    REQUIRE(seconds.duration_ticks == 180);
    REQUIRE(minutes.duration_ticks == 7'200);
    REQUIRE(hours.duration_ticks == 864'000);
}

TEST_CASE("Time-skip request rejects zero and unknown duration units")
{
    REQUIRE_THROWS_AS(
        make_time_skip_request(0, 0, TimeSkipUnit::seconds),
        std::invalid_argument);
    REQUIRE_THROWS_AS(
        make_time_skip_request(0, 1, static_cast<TimeSkipUnit>(255)),
        std::invalid_argument);
}

TEST_CASE("Time-skip duration conversion rejects multiplication overflow")
{
    REQUIRE_THROWS_AS(
        make_time_skip_request(
            0, std::numeric_limits<std::uint64_t>::max(), TimeSkipUnit::seconds),
        std::overflow_error);
}

TEST_CASE("Time skip without scheduled events executes every pipeline tick to target")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 5, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE(result.start_tick == 0);
    REQUIRE(result.target_tick == 300);
    REQUIRE(result.last_successful_tick == 300);
    REQUIRE(clock.now() == 300);
    REQUIRE(runtime.pending_ticks() == 0);
}

TEST_CASE("Time skip processes one scheduled event at its own tick and continues")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto event_id = scheduler.schedule(3, 0, "world.notice", {}, 0);
    int handled = 0;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.notice",
        [&handled](const TickContext&, const EventRecord&)
        {
            ++handled;
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 6, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE(clock.now() == 360);
    REQUIRE(handled == 1);
    REQUIRE(scheduler.state(event_id) == ScheduledEventState::completed);
    REQUIRE(result.segments_processed >= 2);
}

TEST_CASE("Time skip segments at multiple event ticks and preserves deterministic order")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto late = scheduler.schedule(5, 4, "world.record", payload_with_byte(3), 0);
    const auto first = scheduler.schedule(2, 0, "world.record", payload_with_byte(1), 0);
    const auto second = scheduler.schedule(2, 0, "world.record", payload_with_byte(2), 0);
    std::vector<std::uint64_t> handled;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.record",
        [&handled](const TickContext&, const EventRecord& event)
        {
            handled.push_back(event.id.value);
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 6, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE(clock.now() == 360);
    REQUIRE((handled == std::vector<std::uint64_t>{first.value, second.value, late.value}));
    REQUIRE(scheduler.state(first) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(second) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(late) == ScheduledEventState::completed);
}

TEST_CASE("Events sharing a tick all run once in scheduler order")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto lower_priority = scheduler.schedule(2, 10, "world.same", {}, 0);
    const auto first = scheduler.schedule(2, -2, "world.same", {}, 0);
    const auto second = scheduler.schedule(2, -2, "world.same", {}, 0);
    std::vector<EventId> handled;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.same",
        [&handled](const TickContext&, const EventRecord& event)
        {
            handled.push_back(event.id);
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 3, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE((handled == std::vector<EventId>{first, second, lower_priority}));
    REQUIRE(handled.size() == 3);
    REQUIRE(scheduler.state(first) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(second) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(lower_priority) == ScheduledEventState::completed);
}

TEST_CASE("An event handler can schedule a future event used by a later segment")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto initial = scheduler.schedule(2, 0, "world.spawn", {}, 0);
    EventId generated{};
    std::vector<std::string> handled;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.spawn",
        [&scheduler, &generated, &handled](
            const TickContext& context, const EventRecord&)
        {
            handled.emplace_back("spawn");
            generated = scheduler.schedule(
                context.target_tick + 2, 0, "world.followup", {}, context.target_tick);
            return PipelineOperationResult::success();
        });
    handlers.register_handler("world.followup",
        [&handled](const TickContext&, const EventRecord&)
        {
            handled.emplace_back("followup");
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 6, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE((handled == std::vector<std::string>{"spawn", "followup"}));
    REQUIRE(scheduler.state(initial) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(generated) == ScheduledEventState::completed);
    REQUIRE(clock.now() == 360);
}

TEST_CASE("Critical non-player event is handled and does not interrupt time skip")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto event_id = scheduler.schedule(2, 0, "danger.alert", payload_with_byte(0), 0);
    int handled = 0;
    EventHandlerRegistry handlers;
    handlers.register_handler("danger.alert",
        [&handled](const TickContext&, const EventRecord&)
        {
            ++handled;
            return PipelineOperationResult::success();
        });
    const auto classifier = [](const TickContext&, const EventRecord& event)
    {
        return event.event_type == "danger.alert"
            && !event.payload.bytes.empty()
            && event.payload.bytes.front() == std::byte{1};
    };
    ScheduledEventPipeline pipeline{scheduler, handlers, {}, classifier};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 4, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE(clock.now() == 240);
    REQUIRE(handled == 1);
    REQUIRE(scheduler.state(event_id) == ScheduledEventState::completed);
}

TEST_CASE("Critical event is handled and committed before time skip interruption")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto event_id = scheduler.schedule(3, 0, "combat.attack", {}, 0);
    int handled = 0;
    int commits = 0;
    EventHandlerRegistry handlers;
    handlers.register_handler("combat.attack",
        [&handled](const TickContext&, const EventRecord&)
        {
            ++handled;
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler,
        handlers,
        [&commits](const TickContext&) {
            ++commits;
            return PipelineOperationResult::success();
        },
        [](const TickContext&, const EventRecord& event) {
            return event.event_type == "combat.attack";
        }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 10, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(result.target_tick == 600);
    REQUIRE(result.last_successful_tick == 3);
    REQUIRE(clock.now() == 3);
    REQUIRE(handled == 1);
    REQUIRE(commits == 3);
    REQUIRE(scheduler.state(event_id) == ScheduledEventState::completed);
}

TEST_CASE("Criticality is evaluated from event payload and supplied world context")
{
    const auto run = [](std::uint8_t player_region, std::uint8_t event_region)
    {
        WorldClock clock;
        SimulationScheduler scheduler;
        static_cast<void>(scheduler.schedule(
            2, 0, "threat.report", payload_with_byte(event_region), 0));
        EventHandlerRegistry handlers;
        handlers.register_handler("threat.report",
            [](const TickContext&, const EventRecord&) {
                return PipelineOperationResult::success();
            });
        const auto classifier = [player_region](
            const TickContext&, const EventRecord& event)
        {
            return event.event_type == "threat.report"
                && !event.payload.bytes.empty()
                && std::to_integer<std::uint8_t>(event.payload.bytes.front())
                    == player_region;
        };
        ScheduledEventPipeline pipeline{scheduler, handlers, {}, classifier};
        SimulationRuntime runtime{clock, pipeline};
        TimeSkipController controller{runtime, pipeline};
        return controller.execute(
            make_time_skip_request(0, 4, TimeSkipUnit::seconds));
    };

    const auto remote = run(7, 8);
    const auto local = run(7, 7);

    REQUIRE(remote.status == TimeSkipStatus::completed);
    REQUIRE(remote.last_successful_tick == 240);
    REQUIRE(local.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(local.last_successful_tick == 2);
}



TEST_CASE("Same-tick criticality observes context changes from earlier ordered handlers")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto movement = scheduler.schedule(2, -1, "world.move", {}, 0);
    const auto threat = scheduler.schedule(2, 0, "threat.report", payload_with_byte(8), 0);
    std::uint8_t player_region = 7;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.move",
        [&player_region](const TickContext&, const EventRecord&) {
            player_region = 8;
            return PipelineOperationResult::success();
        });
    handlers.register_handler("threat.report",
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler, handlers, {},
        [&player_region](const TickContext&, const EventRecord& event) {
            return event.event_type == "threat.report"
                && !event.payload.bytes.empty()
                && std::to_integer<std::uint8_t>(event.payload.bytes.front())
                    == player_region;
        }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(TimeSkipRequest{0, 2, "ordered-context"});

    REQUIRE(result.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(result.last_successful_tick == 2);
    REQUIRE(player_region == 8);
    REQUIRE(scheduler.state(movement) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(threat) == ScheduledEventState::completed);
}

TEST_CASE("Criticality is evaluated before the event handler changes world context")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    static_cast<void>(scheduler.schedule(2, 0, "danger.local", {}, 0));
    bool player_is_exposed = true;
    EventHandlerRegistry handlers;
    handlers.register_handler("danger.local",
        [&player_is_exposed](const TickContext&, const EventRecord&) {
            player_is_exposed = false;
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler, handlers, {},
        [&player_is_exposed](const TickContext&, const EventRecord&) {
            return player_is_exposed;
        }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 4, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(result.last_successful_tick == 2);
    REQUIRE_FALSE(player_is_exposed);
    REQUIRE(clock.now() == 2);
}

TEST_CASE("All same-tick events finish before a critical interruption is reported")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto critical = scheduler.schedule(2, -1, "danger.local", {}, 0);
    const auto ordinary = scheduler.schedule(2, 5, "world.ordinary", {}, 0);
    std::vector<EventId> handled;
    EventHandlerRegistry handlers;
    handlers.register_handler("danger.local",
        [&handled](const TickContext&, const EventRecord& event) {
            handled.push_back(event.id);
            return PipelineOperationResult::success();
        });
    handlers.register_handler("world.ordinary",
        [&handled](const TickContext&, const EventRecord& event) {
            handled.push_back(event.id);
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler, handlers, {},
        [](const TickContext&, const EventRecord& event) {
            return event.event_type == "danger.local";
        }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 4, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(handled == std::vector<EventId>{critical, ordinary});
    REQUIRE(scheduler.state(critical) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(ordinary) == ScheduledEventState::completed);
    REQUIRE(clock.now() == 2);
}

TEST_CASE("Critical event generated for post-simulation phase also interrupts after commit")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto first = scheduler.schedule(2, 0, "world.trigger", {}, 0);
    EventId generated{};
    int commits = 0;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.trigger",
        [&scheduler, &generated](const TickContext& context, const EventRecord&) {
            generated = scheduler.schedule(
                context.target_tick, 0, "danger.post", {}, context.target_tick);
            return PipelineOperationResult::success();
        });
    handlers.register_handler("danger.post",
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler,
        handlers,
        [&commits](const TickContext&) {
            ++commits;
            return PipelineOperationResult::success();
        },
        [](const TickContext&, const EventRecord& event) {
            return event.event_type == "danger.post";
        }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 5, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(result.last_successful_tick == 2);
    REQUIRE(commits == 2);
    REQUIRE(scheduler.state(first) == ScheduledEventState::completed);
    REQUIRE(scheduler.state(generated) == ScheduledEventState::completed);
}

TEST_CASE("Critical event on the requested target tick is processed before interruption")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto event_id = scheduler.schedule(4, 0, "danger.target", {}, 0);
    EventHandlerRegistry handlers;
    handlers.register_handler("danger.target",
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler, handlers, {},
        [](const TickContext&, const EventRecord&) { return true; }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        TimeSkipRequest{0, 4, "target-tick"});

    REQUIRE(result.status == TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(result.target_tick == 4);
    REQUIRE(result.last_successful_tick == 4);
    REQUIRE(scheduler.state(event_id) == ScheduledEventState::completed);
}

TEST_CASE("Cancellation stops at a safe committed tick and preserves prior progress")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 10, TimeSkipUnit::seconds),
        [&clock] { return clock.now() >= 3; });

    REQUIRE(result.status == TimeSkipStatus::cancelled);
    REQUIRE(result.last_successful_tick == 3);
    REQUIRE(clock.now() == 3);
}

TEST_CASE("Cancellation before the first tick preserves the initial world state")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 10, TimeSkipUnit::seconds),
        [] { return true; });

    REQUIRE(result.status == TimeSkipStatus::cancelled);
    REQUIRE(result.last_successful_tick == 0);
    REQUIRE(result.segments_processed == 0);
    REQUIRE(clock.now() == 0);
}

TEST_CASE("Phase failure is reported as failure and scheduler checkpoint is restored")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto event_id = scheduler.schedule(2, 0, "world.fail", {}, 0);
    EventHandlerRegistry handlers;
    handlers.register_handler("world.fail",
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    pipeline.register_system(
        {"test.injected-failure", TickPhase::world_state_transitions, 0},
        [](const TickContext& context) {
            if (context.target_tick == 2)
            {
                return PipelineOperationResult::failure("injected phase failure");
            }
            return PipelineOperationResult::success();
        });
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 4, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::failed);
    REQUIRE(result.last_successful_tick == 1);
    REQUIRE(clock.now() == 1);
    REQUIRE(scheduler.state(event_id) == ScheduledEventState::pending);
    REQUIRE_FALSE(runtime.is_faulted());
}

TEST_CASE("Commit failure is fail-stop and is never automatically retried")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto event_id = scheduler.schedule(2, 0, "world.commit", {}, 0);
    int commits = 0;
    EventHandlerRegistry handlers;
    handlers.register_handler("world.commit",
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline pipeline{
        scheduler, handlers,
        [&commits](const TickContext& context) {
            ++commits;
            if (context.target_tick == 2)
            {
                return PipelineOperationResult::failure("injected commit failure");
            }
            return PipelineOperationResult::success();
        }};
    SimulationRuntime runtime{clock, pipeline};
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 4, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::failed);
    REQUIRE(result.last_successful_tick == 1);
    REQUIRE(runtime.is_faulted());
    REQUIRE(commits == 2);
    REQUIRE(clock.now() == 1);
    REQUIRE(scheduler.state(event_id) == ScheduledEventState::claimed);
    REQUIRE(pipeline.pre_tick_checkpoint().has_value());
    REQUIRE(pipeline.pre_tick_checkpoint()->state(event_id)
        == ScheduledEventState::pending);
}

TEST_CASE("Time skip rejects stale requests and target tick overflow")
{
    {
        WorldClock clock{5};
        SimulationScheduler scheduler;
        EventHandlerRegistry handlers;
        ScheduledEventPipeline pipeline{scheduler, handlers};
        SimulationRuntime runtime{clock, pipeline};
        TimeSkipController controller{runtime, pipeline};

        const auto stale = controller.execute(
            make_time_skip_request(4, 1, TimeSkipUnit::seconds));
        REQUIRE(stale.status == TimeSkipStatus::failed);
        REQUIRE(stale.target_tick == 64);
        REQUIRE(stale.last_successful_tick == 5);
        REQUIRE(clock.now() == 5);
    }
    {
        WorldClock clock{std::numeric_limits<WorldTick>::max() - 2};
        SimulationScheduler scheduler;
        EventHandlerRegistry handlers;
        ScheduledEventPipeline pipeline{scheduler, handlers};
        SimulationRuntime runtime{clock, pipeline};
        TimeSkipController controller{runtime, pipeline};
        const TimeSkipRequest overflowing{
            clock.now(), 3, "test.requester"};
        const auto result = controller.execute(overflowing);
        REQUIRE(result.status == TimeSkipStatus::failed);
        REQUIRE(clock.now() == std::numeric_limits<WorldTick>::max() - 2);
    }
}



TEST_CASE("Time skip samples unobserved elapsed time before validating carry")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    FakeMonotonicClock monotonic;
    SimulationRuntime runtime{clock, pipeline, monotonic};

    monotonic.set(0);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());
    monotonic.set(20'000'000ULL);

    TimeSkipController controller{runtime, pipeline};
    const auto result = controller.execute(
        TimeSkipRequest{0, 60, "unobserved-real-time"});

    REQUIRE(result.status == TimeSkipStatus::failed);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 1);

    REQUIRE(runtime.step_one_tick());
    REQUIRE(clock.now() == 1);
    REQUIRE(runtime.pending_ticks() == 0);

    monotonic.set(34'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 1);
    REQUIRE(runtime.pending_ticks() == 1);
}

TEST_CASE("Time skip preserves unsampled fractional elapsed time at request boundary")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    FakeMonotonicClock monotonic;
    SimulationRuntime runtime{clock, pipeline, monotonic};

    monotonic.set(0);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());
    monotonic.set(8'000'000ULL);

    TimeSkipController controller{runtime, pipeline};
    const auto result = controller.execute(
        TimeSkipRequest{0, 2, "unsampled-fraction"});

    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE(clock.now() == 2);

    monotonic.set(17'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 1);
    REQUIRE(runtime.pending_ticks() == 1);
}

TEST_CASE("Time skip preserves a previously accumulated fractional real-time tick")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    FakeMonotonicClock monotonic;
    SimulationRuntime runtime{clock, pipeline, monotonic};

    monotonic.set(0);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());
    monotonic.set(8'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 0);
    REQUIRE(runtime.pending_ticks() == 0);

    TimeSkipController controller{runtime, pipeline};
    const auto result = controller.execute(TimeSkipRequest{0, 2, "fractional-carry"});
    REQUIRE(result.status == TimeSkipStatus::completed);
    REQUIRE(clock.now() == 2);

    monotonic.set(17'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 1);
    REQUIRE(runtime.pending_ticks() == 1);
}

TEST_CASE("Time skip wall duration is excluded from subsequent real-time carry")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    FakeMonotonicClock monotonic;
    SimulationRuntime runtime{clock, pipeline, monotonic};

    monotonic.set(0);
    static_cast<void>(runtime.accumulate_from_monotonic_clock());
    monotonic.set(100'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 6'000);
    while (runtime.pending_ticks() != 0)
    {
        REQUIRE(runtime.step_one_tick());
    }
    const auto start_tick = clock.now();
    REQUIRE(start_tick == 6'000);

    TimeSkipController controller{runtime, pipeline};
    const auto result = controller.execute(
        TimeSkipRequest{start_tick, 10, "monotonic-baseline"},
        [&monotonic, &clock, start_tick] {
            if (clock.now() == start_tick + 1)
            {
                monotonic.set(150'000'000'000ULL);
                return true;
            }
            return false;
        });

    REQUIRE(result.status == TimeSkipStatus::cancelled);
    REQUIRE(clock.now() == start_tick + 1);

    monotonic.set(151'000'000'000ULL);
    REQUIRE(runtime.accumulate_from_monotonic_clock() == 60);
    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("Time skip rejects pending real-time carry instead of reordering it")
{
    WorldClock clock;
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ScheduledEventPipeline pipeline{scheduler, handlers};
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(1s));
    TimeSkipController controller{runtime, pipeline};

    const auto result = controller.execute(
        make_time_skip_request(0, 1, TimeSkipUnit::seconds));

    REQUIRE(result.status == TimeSkipStatus::failed);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 60);
}

TEST_CASE("Time skip rejects paused runtime and mismatched pipeline ownership")
{
    {
        WorldClock clock;
        SimulationScheduler scheduler;
        EventHandlerRegistry handlers;
        ScheduledEventPipeline pipeline{scheduler, handlers};
        SimulationRuntime runtime{clock, pipeline};
        runtime.set_paused(true);
        TimeSkipController controller{runtime, pipeline};
        const auto result = controller.execute(
            make_time_skip_request(0, 1, TimeSkipUnit::seconds));
        REQUIRE(result.status == TimeSkipStatus::failed);
        REQUIRE(clock.now() == 0);
    }
    {
        WorldClock clock;
        SimulationScheduler scheduler_a;
        SimulationScheduler scheduler_b;
        EventHandlerRegistry handlers;
        ScheduledEventPipeline pipeline_a{scheduler_a, handlers};
        ScheduledEventPipeline pipeline_b{scheduler_b, handlers};
        SimulationRuntime runtime{clock, pipeline_a};
        REQUIRE_THROWS_AS(
            (TimeSkipController{runtime, pipeline_b}),
            std::invalid_argument);
    }
}

struct EquivalenceSnapshot final
{
    WorldTick tick{0};
    std::uint64_t state_value{0};
    std::vector<std::string> system_trace;
    std::vector<std::string> event_trace;
    std::vector<std::uint32_t> rng_outputs;
    DeterministicRngState rng_state{};
    std::vector<ScheduledEventState> event_states;
    std::vector<EventRecord> pending_events;
    std::uint64_t state_hash{0};
};

[[nodiscard]] EquivalenceSnapshot run_equivalence_scenario(bool use_time_skip)
{
    WorldClock clock;
    SimulationScheduler scheduler;
    const auto first = scheduler.schedule(2, 0, "world.first", {}, 0);
    const auto second = scheduler.schedule(3, 0, "world.second", {}, 0);
    const auto future_pending = scheduler.schedule(8, 2, "world.pending", payload_with_byte(42), 0);
    std::vector<std::string> event_trace;
    std::vector<std::string> system_trace;
    std::vector<std::uint32_t> rng_outputs;
    std::uint64_t state_value = 0;
    DeterministicRng rng{0x123456789abcdef0ULL, 17};
    EventId generated{};

    EventHandlerRegistry handlers;
    handlers.register_handler("world.first",
        [&scheduler, &event_trace, &state_value, &generated](
            const TickContext& context, const EventRecord&)
        {
            event_trace.emplace_back("first");
            state_value += 11;
            generated = scheduler.schedule(
                context.target_tick + 2, 1, "world.generated", {}, context.target_tick);
            return PipelineOperationResult::success();
        });
    handlers.register_handler("world.second",
        [&event_trace, &state_value](const TickContext&, const EventRecord&)
        {
            event_trace.emplace_back("second");
            state_value += 13;
            return PipelineOperationResult::success();
        });
    handlers.register_handler("world.generated",
        [&event_trace, &state_value](const TickContext&, const EventRecord&)
        {
            event_trace.emplace_back("generated");
            state_value += 17;
            return PipelineOperationResult::success();
        });

    ScheduledEventPipeline pipeline{scheduler, handlers};
    pipeline.register_system(
        {"equivalence.system", TickPhase::actors_and_continuous_simulation, 0},
        [&system_trace, &rng_outputs, &rng, &state_value](const TickContext& context)
        {
            system_trace.push_back("tick." + std::to_string(context.target_tick));
            const auto value = rng.next_u32();
            rng_outputs.push_back(value);
            state_value = state_value * 31 + value;
            return PipelineOperationResult::success();
        });

    SimulationRuntime runtime{clock, pipeline};
    if (use_time_skip)
    {
        TimeSkipController controller{runtime, pipeline};
        const auto result = controller.execute(
            TimeSkipRequest{0, 5, "equivalence"});
        REQUIRE(result.status == TimeSkipStatus::completed);
    }
    else
    {
        static_cast<void>(runtime.accumulate_elapsed(83'333'334ns));
        while (clock.now() < 5)
        {
            REQUIRE(runtime.step_one_tick());
        }
    }

    DeterministicStateHasher hasher;
    hasher.append_u64("world.tick", clock.now());
    hasher.append_u64("world.state", state_value);
    const auto rng_state = rng.state();
    hasher.append_u64("rng.state", rng_state.state);
    hasher.append_u64("rng.increment", rng_state.increment);
    for (const auto& item : system_trace)
    {
        hasher.append_string("system.trace", item);
    }
    for (const auto& item : event_trace)
    {
        hasher.append_string("event.trace", item);
    }
    const std::array event_ids{first, second, generated, future_pending};
    std::vector<ScheduledEventState> event_states;
    for (const auto id : event_ids)
    {
        event_states.push_back(scheduler.state(id));
        hasher.append_u8("event.state", static_cast<std::uint8_t>(scheduler.state(id)));
    }
    const auto pending = scheduler.pending_events();
    for (const auto& event : pending)
    {
        hasher.append_u64("pending.id", event.id.value);
        hasher.append_u64("pending.tick", event.order.scheduled_tick);
        hasher.append_i32("pending.priority", event.order.priority);
        hasher.append_u64("pending.sequence", event.order.stable_sequence);
        hasher.append_string("pending.type", event.event_type);
        hasher.append_u32("pending.payload.schema", event.payload.schema_version);
        for (const auto byte : event.payload.bytes)
        {
            hasher.append_u8(
                "pending.payload.byte", std::to_integer<std::uint8_t>(byte));
        }
    }

    return {
        clock.now(),
        state_value,
        std::move(system_trace),
        std::move(event_trace),
        std::move(rng_outputs),
        rng_state,
        std::move(event_states),
        pending,
        hasher.finish()
    };
}

TEST_CASE("Time skip is observationally equivalent to normal tick execution")
{
    const auto normal = run_equivalence_scenario(false);
    const auto skipped = run_equivalence_scenario(true);

    REQUIRE(skipped.tick == normal.tick);
    REQUIRE(skipped.tick == 5);
    REQUIRE(skipped.state_value == normal.state_value);
    REQUIRE(skipped.system_trace == normal.system_trace);
    REQUIRE(skipped.event_trace == normal.event_trace);
    REQUIRE(skipped.rng_outputs == normal.rng_outputs);
    REQUIRE(skipped.rng_state == normal.rng_state);
    REQUIRE(skipped.event_states == normal.event_states);
    REQUIRE(skipped.pending_events.size() == normal.pending_events.size());
    REQUIRE(skipped.pending_events.size() == 1);
    REQUIRE(skipped.pending_events[0].id == normal.pending_events[0].id);
    REQUIRE(skipped.pending_events[0].order == normal.pending_events[0].order);
    REQUIRE(skipped.pending_events[0].event_type == normal.pending_events[0].event_type);
    REQUIRE(skipped.pending_events[0].payload.schema_version
        == normal.pending_events[0].payload.schema_version);
    REQUIRE(skipped.pending_events[0].payload.bytes
        == normal.pending_events[0].payload.bytes);
    REQUIRE(skipped.pending_events[0].payload.bytes
        == std::vector<std::byte>{std::byte{42}});
    REQUIRE(skipped.state_hash == normal.state_hash);
}

TEST_CASE("Independent World Instances time-skip without sharing clocks or schedulers")
{
    auto definition = std::make_shared<const WorldDefinition>(make_test_calendar());
    WorldCalendarEpoch first_epoch;
    first_epoch.year = 100;
    WorldCalendarEpoch second_epoch;
    second_epoch.year = 900;
    WorldInstance first_world{definition, first_epoch};
    WorldInstance second_world{definition, second_epoch};

    SimulationScheduler first_scheduler;
    SimulationScheduler second_scheduler;
    const auto first_event = first_scheduler.schedule(2, 0, "world.first", {}, 0);
    EventHandlerRegistry first_handlers;
    EventHandlerRegistry second_handlers;
    int first_handled = 0;
    int second_handled = 0;
    first_handlers.register_handler("world.first",
        [&first_handled](const TickContext&, const EventRecord&) {
            ++first_handled;
            return PipelineOperationResult::success();
        });
    second_handlers.register_handler("world.second",
        [&second_handled](const TickContext&, const EventRecord&) {
            ++second_handled;
            return PipelineOperationResult::success();
        });
    ScheduledEventPipeline first_pipeline{first_scheduler, first_handlers};
    ScheduledEventPipeline second_pipeline{second_scheduler, second_handlers};
    SimulationRuntime first_runtime{first_world.world_clock(), first_pipeline};
    SimulationRuntime second_runtime{second_world.world_clock(), second_pipeline};
    TimeSkipController first_controller{first_runtime, first_pipeline};
    TimeSkipController second_controller{second_runtime, second_pipeline};

    const auto first_result = first_controller.execute(
        make_time_skip_request(0, 3, TimeSkipUnit::seconds));
    const auto second_result = second_controller.execute(
        make_time_skip_request(0, 2, TimeSkipUnit::seconds));

    REQUIRE(first_result.status == TimeSkipStatus::completed);
    REQUIRE(second_result.status == TimeSkipStatus::completed);
    REQUIRE(first_world.world_clock().now() == 180);
    REQUIRE(second_world.world_clock().now() == 120);
    REQUIRE(first_handled == 1);
    REQUIRE(second_handled == 0);
    REQUIRE(first_scheduler.state(first_event) == ScheduledEventState::completed);
    REQUIRE(second_scheduler.pending_events().empty());
    REQUIRE(first_world.calendar().date_at(0).year == 100);
    REQUIRE(second_world.calendar().date_at(0).year == 900);
    REQUIRE(first_world.calendar().date_at(180).year == 100);
    REQUIRE(second_world.calendar().date_at(120).year == 900);
}

} // namespace
