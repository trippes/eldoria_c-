#include "eldoria/simulation/scheduled_event_pipeline.hpp"
#include "eldoria/simulation/regional_event_ledger.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include "eldoria/simulation/world_clock.hpp"
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstddef>
#include <span>
#include <cstdint>
#include <memory>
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
                              [&scheduler, &dispatched, &generated,
                               first_id](const TickContext &context, const EventRecord &event)
                              {
                                  dispatched.push_back(event.id.value);
                                  if (!generated && event.id.value == first_id)
                                  {
                                      generated = true;
                                      static_cast<void>(scheduler.schedule(context.target_tick,
                                                                           -100, "world.change", {},
                                                                           context.target_tick));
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
                              [&dispatch_count](const TickContext &, const EventRecord &)
                              {
                                  ++dispatch_count;
                                  return PipelineOperationResult::success();
                              });
    ScheduledEventPipeline pipeline{scheduler, handlers};
    pipeline.register_system(
        {"test.fail", TickPhase::world_state_transitions, 0}, [](const TickContext &)
        { return PipelineOperationResult::failure("injected phase failure"); });
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{33'333'334}));
    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    REQUIRE(scheduler.state(id) == ScheduledEventState::pending);
    REQUIRE(clock.now() == 0);
    REQUIRE(runtime.pending_ticks() == 2);

    EventHandlerRegistry retry_handlers;
    retry_handlers.register_handler("world.change",
                                    [&dispatch_count](const TickContext &, const EventRecord &)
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
    handlers.register_handler("world.change", [](const TickContext &, const EventRecord &)
                              { return PipelineOperationResult::success(); });
    ScheduledEventPipeline pipeline{
        scheduler, handlers, [](const TickContext &)
        { return PipelineOperationResult::failure("injected commit failure"); }};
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

    // Explicit recovery uses the pre-tick scheduler checkpoint after the caller
    // has reconciled the failed world commit.
    SimulationScheduler recovered_scheduler = *pipeline.pre_tick_checkpoint();
    EventHandlerRegistry recovery_handlers;
    recovery_handlers.register_handler("world.change", [](const TickContext &, const EventRecord &)
                                       { return PipelineOperationResult::success(); });
    ScheduledEventPipeline recovery_pipeline{recovered_scheduler, recovery_handlers};
    SimulationRuntime recovery_runtime{clock, recovery_pipeline};
    static_cast<void>(recovery_runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));
    REQUIRE(recovery_runtime.step_one_tick());
    REQUIRE(recovered_scheduler.state(id) == ScheduledEventState::completed);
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

namespace
{
class FlagPreparedTickCommit final : public PreparedTickCommit
{
  public:
    explicit FlagPreparedTickCommit(bool &published) : published_{published} {}

    void publish() noexcept override
    {
        published_ = true;
    }

  private:
    bool &published_;
};
} // namespace

TEST_CASE("Prepared tick commit validates scheduler candidate before no-fail publish")
{
    SimulationScheduler scheduler;
    const auto id = scheduler.schedule(1, 0, "world.change", {}, 0);
    EventHandlerRegistry handlers;
    handlers.register_handler("world.change", [](const TickContext &, const EventRecord &)
                              { return PipelineOperationResult::success(); });

    bool published = false;
    ScheduledEventPipeline::PrepareCommitCallback prepare = [&published](const TickContext &)
    {
        return PreparedTickCommitResult::success(
            std::make_unique<FlagPreparedTickCommit>(published));
    };
    ScheduledEventPipeline pipeline{scheduler, handlers, {}, {}, prepare};
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));

    REQUIRE(runtime.step_one_tick());
    CHECK(published);
    CHECK(scheduler.state(id) == ScheduledEventState::completed);
    CHECK(scheduler.last_committed_tick() == 1);
}

TEST_CASE("Failed prepared tick commit does not publish or advance scheduler")
{
    SimulationScheduler scheduler;
    const auto id = scheduler.schedule(1, 0, "world.change", {}, 0);
    EventHandlerRegistry handlers;
    handlers.register_handler("world.change", [](const TickContext &, const EventRecord &)
                              { return PipelineOperationResult::success(); });

    bool published = false;
    ScheduledEventPipeline::PrepareCommitCallback prepare = [&published](const TickContext &)
    { return PreparedTickCommitResult::failure("injected prepare failure"); };
    ScheduledEventPipeline pipeline{scheduler, handlers, {}, {}, prepare};
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));

    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    CHECK_FALSE(published);
    CHECK(clock.now() == 0);
    CHECK(scheduler.state(id) == ScheduledEventState::claimed);
    REQUIRE(pipeline.pre_tick_checkpoint().has_value());
    CHECK(pipeline.pre_tick_checkpoint()->state(id) == ScheduledEventState::pending);
}

TEST_CASE("Scheduled Important/Critical event receipt commits atomically with scheduler tick")
{
    SimulationScheduler scheduler;
    EventPayload payload;
    payload.schema_version = 3;
    payload.bytes = {std::byte{0x2A}};
    const auto id = scheduler.schedule(1, -25, "world.change", payload, 0);
    const auto scheduled = scheduler.snapshot().pending_events.front();

    RegionalEventLedger ledger{eldoria::world::WorldId{7}, 8};
    REQUIRE(ledger.enqueue_scheduled(scheduled, eldoria::world::WorldId{7},
                                     eldoria::world::LocalAreaId{4}, "eldoria.ecology",
                                     "eldoria.notifications", RegionalEventImportance::critical,
                                     true, 1));
    EventHandlerRegistry handlers;
    handlers.register_handler("world.change", [](const TickContext &, const EventRecord &)
                              { return PipelineOperationResult::success(); });
    ScheduledEventPipeline::PrepareDispatchedEventsCommitCallback prepare =
        [&ledger](const TickContext &context, std::span<const EventRecord> dispatched)
    {
        return ledger.prepare_dispatched_event_receipts(dispatched, context.target_tick, 0xC0FFEEULL);
    };
    ScheduledEventPipeline::CriticalEventClassifier classifier =
        [&ledger](const TickContext &, const EventRecord &event)
    {
        return ledger.is_critical_event(event.id);
    };
    ScheduledEventPipeline pipeline{scheduler, handlers, {}, classifier, {}, prepare};
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));

    REQUIRE(runtime.step_one_tick());
    CHECK(scheduler.state(id) == ScheduledEventState::completed);
    CHECK(ledger.has_receipt(id, "eldoria.notifications"));
    CHECK(ledger.pending_events().empty());
    CHECK(pipeline.critical_event_seen_this_tick());
}


TEST_CASE("Mismatched durable event metadata aborts tick before scheduler commit")
{
    SimulationScheduler scheduler;
    EventPayload payload;
    payload.schema_version = 1;
    payload.bytes = {std::byte{0x2A}};
    const auto id = scheduler.schedule(1, 0, "world.change", payload, 0);
    const auto scheduled = scheduler.snapshot().pending_events.front();
    RegionalEventLedger ledger{eldoria::world::WorldId{7}, 8};
    RegionalEventMetadata metadata;
    metadata.id = scheduled.id;
    metadata.world = eldoria::world::WorldId{7};
    metadata.local_area = eldoria::world::LocalAreaId{4};
    metadata.world_tick = scheduled.order.scheduled_tick;
    metadata.scheduler_priority = scheduled.order.priority;
    metadata.event_type = "different.event";
    metadata.producer_system_id = "eldoria.ecology";
    metadata.consumer_system_id = "eldoria.notifications";
    metadata.schema_version = scheduled.payload.schema_version;
    metadata.importance = RegionalEventImportance::important;
    metadata.deterministic_sequence = scheduled.order.stable_sequence;
    metadata.payload = scheduled.payload.bytes;
    REQUIRE(ledger.enqueue(std::move(metadata)));
    EventHandlerRegistry handlers;
    handlers.register_handler("world.change", [](const TickContext &, const EventRecord &)
                              { return PipelineOperationResult::success(); });
    ScheduledEventPipeline::PrepareDispatchedEventsCommitCallback prepare =
        [&ledger](const TickContext &context, std::span<const EventRecord> dispatched)
    {
        return ledger.prepare_dispatched_event_receipts(dispatched, context.target_tick);
    };
    ScheduledEventPipeline pipeline{scheduler, handlers, {}, {}, {}, prepare};
    WorldClock clock;
    SimulationRuntime runtime{clock, pipeline};
    static_cast<void>(runtime.accumulate_elapsed(std::chrono::nanoseconds{16'666'667}));
    REQUIRE_THROWS_AS(runtime.step_one_tick(), std::runtime_error);
    CHECK(clock.now() == 0);
    CHECK(scheduler.state(id) == ScheduledEventState::claimed);
    CHECK_FALSE(ledger.has_receipt(id, "eldoria.notifications"));
    CHECK(ledger.pending_events().size() == 1);
}

