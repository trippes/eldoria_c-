#include "eldoria/simulation/action_system_pipeline.hpp"
#include "eldoria/simulation/action_system_persistence.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include "eldoria/simulation/time_skip_controller.hpp"
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <fstream>
#include <memory>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace eldoria::simulation
{
struct ActionSystemTestAccess final
{
    static void set_world_tick(WorldInstance& world, core::time::WorldTick tick)
    {
        world.world_clock_.advance_to(tick);
    }
    static void set_next_action_id(ActionSystem& actions, std::uint64_t next)
    {
        actions.next_action_id_ = next;
        actions.action_ids_exhausted_ = false;
    }
    static void set_next_command_sequence(ActionSystem& actions, std::uint64_t next)
    {
        actions.next_command_sequence_ = next;
        actions.command_sequences_exhausted_ = false;
    }
};
}

namespace {
using namespace eldoria::simulation;
using eldoria::core::time::WorldTick;
using namespace std::chrono_literals;

std::shared_ptr<const WorldDefinition> make_world_definition()
{
    const std::string path = std::string{ELDORIA_SOURCE_DIR}
        + "/content/calendars/eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input) throw std::runtime_error{"Cannot open standard calendar asset"};
    return std::make_shared<const WorldDefinition>(load_world_calendar_definition(input));
}
std::shared_ptr<const ActionDefinition> fixed(
    std::string id, WorldTick ticks, std::vector<std::string> channels = {"hands"},
    ActionCriticalInterruptionPolicy policy = ActionCriticalInterruptionPolicy::interrupt)
{
    return std::make_shared<const ActionDefinition>(
        std::move(id), 1, FixedActionDuration{ticks}, std::move(channels), policy);
}
void tick(SimulationRuntime& runtime)
{
    static_cast<void>(runtime.accumulate_elapsed(16'666'667ns));
    REQUIRE(runtime.step_one_tick());
}
}

TEST_CASE("Action definitions reject invalid identity, schema, duration and channels")
{
    REQUIRE_THROWS_AS((ActionDefinition{"", 1, FixedActionDuration{1}}), std::invalid_argument);
    REQUIRE_THROWS_AS((ActionDefinition{"valid", 0, FixedActionDuration{1}}), std::invalid_argument);
    REQUIRE_THROWS_AS((ActionDefinition{"valid", 1, FixedActionDuration{0}}), std::invalid_argument);
    REQUIRE_THROWS_AS((ActionDefinition{"valid", 1, FixedActionDuration{1}, {"hands", "hands"}}), std::invalid_argument);
    REQUIRE_THROWS_AS((ActionDefinition{"valid", 1, FixedActionDuration{1}, {"bad channel"}}), std::invalid_argument);
    REQUIRE_THROWS_AS((ActionDefinition{"valid", 1, VariableActionDuration{}}), std::invalid_argument);
    const ActionDefinition default_policy{"default.policy",1,FixedActionDuration{1}};
    REQUIRE(default_policy.interruption_policy()==ActionCriticalInterruptionPolicy::continue_action);
}

TEST_CASE("Actor IDs are strong, nonzero and registered per World Instance")
{
    auto definition=make_world_definition(); WorldInstance world{definition,{}};
    ActionSystem actions{world};
    REQUIRE_THROWS_AS((ActionSystem{world}),std::logic_error);
    REQUIRE_THROWS_AS(actions.register_actor(ActorId{0}),std::invalid_argument);
    actions.register_actor(ActorId{4});
    REQUIRE_THROWS_AS(actions.register_actor(ActorId{4}),std::logic_error);
    actions.unregister_actor(ActorId{4});
    REQUIRE_THROWS_AS(actions.register_actor(ActorId{4}),std::logic_error);
    REQUIRE_FALSE(actions.request_action(ActorId{5},fixed("unknown.actor",1)).accepted);
}

TEST_CASE("A WorldInstance cannot recreate its ActionSystem and reuse action IDs")
{
    WorldInstance world{make_world_definition(),{}};
    {
        ActionSystem first{world};
        first.register_actor(ActorId{1});
        REQUIRE(first.request_action(ActorId{1},fixed("first.lifetime",2)).action_id->value==1);
    }
    REQUIRE_THROWS_AS((ActionSystem{world}),std::logic_error);
}

TEST_CASE("Action instances validate and retain versioned payloads")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    pipeline.actions().register_actor(ActorId{1});
    auto definition=std::make_shared<const ActionDefinition>(
        "payload.action",3,2,FixedActionDuration{2});
    const auto invalid=pipeline.actions().request_action(
        ActorId{1},definition,ActionPayload{1,{std::byte{0x2A}}});
    REQUIRE_FALSE(invalid.accepted);
    REQUIRE(invalid.reason=="payload_schema_mismatch");
    const auto accepted=pipeline.actions().request_action(
        ActorId{1},definition,ActionPayload{2,{std::byte{0x2A},std::byte{0x7F}}});
    REQUIRE(accepted.accepted);
    const auto view=pipeline.actions().find(*accepted.action_id);
    REQUIRE(view->definition_version==3);
    REQUIRE(view->payload.schema_version==2);
    REQUIRE(view->payload.bytes==std::vector<std::byte>{std::byte{0x2A},std::byte{0x7F}});
}

TEST_CASE("Fixed action target overflow is rejected before allocating an ActionId")
{
    WorldInstance world{make_world_definition(),{}};
    ActionSystem actions{world};
    actions.register_actor(ActorId{1});
    ActionSystemTestAccess::set_world_tick(
        world,std::numeric_limits<WorldTick>::max()-1);
    const auto overflow=actions.request_action(ActorId{1},fixed("overflow",2));
    REQUIRE_FALSE(overflow.accepted);
    REQUIRE(overflow.reason=="target_tick_overflow");
    const auto last=actions.request_action(ActorId{1},fixed("last.tick",1));
    REQUIRE(last.accepted);
    REQUIRE(last.action_id->value==1);
    REQUIRE(actions.find(*last.action_id)->target_tick==std::numeric_limits<WorldTick>::max());
}

TEST_CASE("ActionId maximum is issued once and then reports exhaustion")
{
    WorldInstance world{make_world_definition(),{}};
    ActionSystem actions{world};
    actions.register_actor(ActorId{1});
    ActionSystemTestAccess::set_next_action_id(
        actions,std::numeric_limits<std::uint64_t>::max());
    const auto maximum=actions.request_action(ActorId{1},fixed("max.id",1,{"hands"}));
    REQUIRE(maximum.accepted);
    REQUIRE(maximum.action_id->value==std::numeric_limits<std::uint64_t>::max());
    const auto exhausted=actions.request_action(ActorId{1},fixed("after.max",1,{"mind"}));
    REQUIRE_FALSE(exhausted.accepted);
    REQUIRE(exhausted.reason=="action_id_exhausted");
}

TEST_CASE("World Instances sharing one definition have isolated action registries")
{
    auto definition=make_world_definition(); WorldInstance first{definition,{}},second{definition,{}};
    ActionSystem a{first},b{second}; a.register_actor(ActorId{1});
    REQUIRE(a.request_action(ActorId{1},fixed("instance.a",2)).accepted);
    REQUIRE_FALSE(b.request_action(ActorId{1},fixed("instance.b",2)).accepted);
    REQUIRE(a.snapshot().size()==1); REQUIRE(b.snapshot().empty());
}

TEST_CASE("ActionSystemPipeline rejects a Runtime bound to another WorldClock")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    WorldClock unrelated_clock;
    REQUIRE_THROWS_AS((SimulationRuntime{unrelated_clock,pipeline}),std::invalid_argument);
    SimulationRuntime valid_runtime{world.world_clock(),pipeline};
    REQUIRE(world.world_clock().now()==0);
}

TEST_CASE("ActionSystem is registered in the canonical action pipeline phase")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    const auto order=pipeline.registered_system_order();
    REQUIRE(order.size()==1);
    REQUIRE(order[0].id=="eldoria.action-system");
    REQUIRE(order[0].phase==TickPhase::actions_and_activities);
}

TEST_CASE("A one-tick fixed action completes exactly at its target tick")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("one.tick",1));
    REQUIRE(request.accepted); REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::accepted);
    tick(runtime); const auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(world.world_clock().now()==1); REQUIRE(result->lifecycle==ActionLifecycle::completed);
    REQUIRE(result->target_tick==1); REQUIRE(result->progress==1);
}

TEST_CASE("Long fixed actions remain running until the exact target tick")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("three.ticks",3));
    tick(runtime); REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::running);
    tick(runtime); REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::running);
    tick(runtime); REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::completed);
}

TEST_CASE("Different channels allow concurrency and shared channels reject deterministically")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    pipeline.actions().register_actor(ActorId{1});
    REQUIRE(pipeline.actions().request_action(ActorId{1},fixed("hands.one",5,{"hands"})).accepted);
    REQUIRE(pipeline.actions().request_action(ActorId{1},fixed("mind.one",5,{"mind"})).accepted);
    const auto rejected=pipeline.actions().request_action(ActorId{1},fixed("hands.two",5,{"hands"}));
    REQUIRE_FALSE(rejected.accepted); REQUIRE(rejected.reason=="channel_capacity_exceeded:hands");
    pipeline.actions().set_channel_capacity(ActorId{1},"tool",2);
    REQUIRE(pipeline.actions().request_action(ActorId{1},fixed("tool.one",5,{"tool"})).accepted);
    REQUIRE(pipeline.actions().request_action(ActorId{1},fixed("tool.two",5,{"tool"})).accepted);
}

TEST_CASE("Cancellation is a staged, one-time terminal transition")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("cancel.me",9));
    REQUIRE(pipeline.actions().request_cancel(*request.action_id,"user_cancelled"));
    tick(runtime); auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(result->lifecycle==ActionLifecycle::cancelled); REQUIRE(result->terminal_reason=="user_cancelled");
    REQUIRE_FALSE(pipeline.actions().request_cancel(*request.action_id));
}

TEST_CASE("Committed terminal events are published once and drained once")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("event.once",1));
    REQUIRE(pipeline.actions().drain_terminal_events().empty());
    tick(runtime);
    tick(runtime); // An undrained terminal result must survive later commits.
    auto events=pipeline.actions().drain_terminal_events();
    REQUIRE(events.size()==1);
    REQUIRE(events[0].action==*request.action_id);
    REQUIRE(events[0].result==ActionLifecycle::completed);
    REQUIRE(events[0].terminal_tick==1);
    REQUIRE(pipeline.actions().drain_terminal_events().empty());
    tick(runtime);
    REQUIRE(pipeline.actions().drain_terminal_events().empty());
}

TEST_CASE("Same-tick terminal commands follow their stable command sequence")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("command.order",8));
    REQUIRE(pipeline.actions().request_cancel(*request.action_id,"first_command"));
    REQUIRE(pipeline.actions().request_interrupt(*request.action_id,"second_command"));
    tick(runtime);
    const auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(result->lifecycle==ActionLifecycle::cancelled);
    REQUIRE(result->terminal_reason=="first_command");
}

TEST_CASE("Terminal command sequence exhaustion is explicit and never wraps")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("command.max",8));
    ActionSystemTestAccess::set_next_command_sequence(
        pipeline.actions(),std::numeric_limits<std::uint64_t>::max());
    REQUIRE(pipeline.actions().request_cancel(*request.action_id,"last_sequence"));
    REQUIRE_FALSE(pipeline.actions().request_interrupt(*request.action_id,"exhausted"));
    tick(runtime);
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::cancelled);
}

TEST_CASE("Explicit interruption is distinct from cancellation")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("interrupt.me",9));
    REQUIRE(pipeline.actions().request_interrupt(*request.action_id,"external"));
    tick(runtime); REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::interrupted);
}

TEST_CASE("Critical due events interrupt opted-in actions in the same tick")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    const auto event=scheduler.schedule(1,0,"critical.threat",{},0);
    EventHandlerRegistry handlers; int handled=0;
    handlers.register_handler("critical.threat",[&](const TickContext&,const EventRecord&){++handled;return PipelineOperationResult::success();});
    ActionSystemPipeline pipeline{world,scheduler,handlers,{},
        [](const TickContext&,const EventRecord&){return true;}};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("interrupt.critical",8));
    tick(runtime); REQUIRE(handled==1); REQUIRE(scheduler.state(event)==ScheduledEventState::completed);
    const auto interrupted = pipeline.actions().find(*request.action_id);
    REQUIRE(interrupted->lifecycle==ActionLifecycle::interrupted);
    REQUIRE(interrupted->last_processed_tick==1);
}

TEST_CASE("Critical events respect the action interruption policy")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    static_cast<void>(scheduler.schedule(1,0,"critical.threat",{},0));
    EventHandlerRegistry handlers;
    handlers.register_handler("critical.threat",[](const TickContext&,const EventRecord&){return PipelineOperationResult::success();});
    ActionSystemPipeline pipeline{world,scheduler,handlers,{},
        [](const TickContext&,const EventRecord&){return true;}};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},
        fixed("continue.critical",5,{"hands"},ActionCriticalInterruptionPolicy::continue_action));
    tick(runtime); REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::running);
}

TEST_CASE("Due-event action creation is rolled back before retry without duplicate IDs")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    static_cast<void>(scheduler.schedule(1,0,"test.create.action",{},0));
    EventHandlerRegistry handlers;
    ActionSystem* actions=nullptr;
    std::vector<ActionId> created_ids;
    handlers.register_handler("test.create.action",
        [&actions,&created_ids](const TickContext&,const EventRecord&)
        {
            const auto request=actions->request_action(ActorId{1},fixed("event.created",5));
            if(!request.accepted || !request.action_id)
                return PipelineOperationResult::failure("action_creation_failed");
            created_ids.push_back(*request.action_id);
            return PipelineOperationResult::success();
        });
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    actions=&pipeline.actions();
    pipeline.actions().register_actor(ActorId{1});
    bool fail=true;
    pipeline.register_system({"test.fail.after.due",TickPhase::world_state_transitions,0},
        [&fail](const TickContext&)
        {
            return fail
                ? PipelineOperationResult::failure("injected_after_due_event")
                : PipelineOperationResult::success();
        });
    SimulationRuntime runtime{world.world_clock(),pipeline};
    static_cast<void>(runtime.accumulate_elapsed(16'666'667ns));

    REQUIRE_THROWS_AS(runtime.step_one_tick(),std::runtime_error);
    REQUIRE(world.world_clock().now()==0);
    REQUIRE(pipeline.actions().snapshot().empty());
    REQUIRE(created_ids.size()==1);

    fail=false;
    REQUIRE(runtime.step_one_tick());
    REQUIRE(created_ids.size()==2);
    REQUIRE(created_ids[0]==created_ids[1]);

    const auto instances=pipeline.actions().snapshot();
    REQUIRE(instances.size()==1);
    REQUIRE(instances.front().id==created_ids.front());
    REQUIRE(instances.front().lifecycle==ActionLifecycle::running);
    REQUIRE(instances.front().progress==1);
}

TEST_CASE("Phase failure rolls back staged action progress and preserves accepted commands")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    bool fail=true;
    pipeline.register_system({"test.fail",TickPhase::post_simulation_events,0},
        [&fail](const TickContext&){return fail?PipelineOperationResult::failure("injected"):PipelineOperationResult::success();});
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("rollback",3));
    static_cast<void>(runtime.accumulate_elapsed(16'666'667ns));
    REQUIRE_THROWS_AS(runtime.step_one_tick(),std::runtime_error); REQUIRE(world.world_clock().now()==0);
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::accepted);
    fail=false; REQUIRE(runtime.step_one_tick());
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::running);
}

TEST_CASE("Commit failure restores action mutations made by due-event handlers")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    static_cast<void>(scheduler.schedule(1,0,"test.commit.create.action",{},0));
    EventHandlerRegistry handlers;
    ActionSystem* actions=nullptr;
    handlers.register_handler("test.commit.create.action",
        [&actions](const TickContext&,const EventRecord&)
        {
            const auto request=actions->request_action(ActorId{1},fixed("commit.event.created",5));
            return request.accepted
                ? PipelineOperationResult::success()
                : PipelineOperationResult::failure(request.reason);
        });
    ActionSystemPipeline pipeline{world,scheduler,handlers,
        [](const TickContext&)
        {
            return PipelineOperationResult::failure("injected_commit_failure");
        }};
    actions=&pipeline.actions();
    pipeline.actions().register_actor(ActorId{1});
    SimulationRuntime runtime{world.world_clock(),pipeline};
    static_cast<void>(runtime.accumulate_elapsed(16'666'667ns));

    REQUIRE_THROWS_AS(runtime.step_one_tick(),std::runtime_error);
    REQUIRE(runtime.is_faulted());
    REQUIRE(world.world_clock().now()==0);
    REQUIRE(pipeline.actions().snapshot().empty());
}

TEST_CASE("Commit failure does not publish staged action state and Runtime fail-stops")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers,
        [](const TickContext&){return PipelineOperationResult::failure("commit failed");}};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("commit.fail",2));
    static_cast<void>(runtime.accumulate_elapsed(16'666'667ns));
    REQUIRE_THROWS_AS(runtime.step_one_tick(),std::runtime_error); REQUIRE(runtime.is_faulted());
    REQUIRE(world.world_clock().now()==0);
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::accepted);
    REQUIRE_THROWS_AS(runtime.step_one_tick(),std::logic_error);
}

TEST_CASE("Variable-duration progress receives exact tick intervals")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    std::vector<std::pair<WorldTick,WorldTick>> intervals;
    auto definition=std::make_shared<const ActionDefinition>("variable",2,2,
        VariableActionDuration{[&](const ActionProgressContext& c){
            REQUIRE(c.payload_schema_version==2);
            REQUIRE(c.payload_bytes.size()==1);
            REQUIRE(c.payload_bytes.front()==std::byte{0x2A});
            intervals.emplace_back(c.from_tick,c.to_tick);
            const auto next=c.current_progress+1; return ActionProgressResult::success(next,next==3);
        }},std::vector<std::string>{"mind"});
    const auto request=pipeline.actions().request_action(
        ActorId{1},definition,ActionPayload{2,{std::byte{0x2A}}});
    tick(runtime); tick(runtime); tick(runtime);
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::completed);
    REQUIRE(intervals==std::vector<std::pair<WorldTick,WorldTick>>{{0,1},{1,2},{2,3}});
}

TEST_CASE("A regressing variable progress value becomes a failed terminal result")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    auto definition=std::make_shared<const ActionDefinition>("regression",1,
        VariableActionDuration{[](const ActionProgressContext& c){
            return ActionProgressResult::success(c.current_progress==0?1:0,false);
        }},std::vector<std::string>{"mind"});
    const auto request=pipeline.actions().request_action(ActorId{1},definition);
    tick(runtime); tick(runtime);
    const auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(result->lifecycle==ActionLifecycle::failed);
    REQUIRE(result->terminal_reason=="progress_regression");
    const auto events=pipeline.actions().drain_terminal_events();
    REQUIRE(events.size()==1);
    REQUIRE(events[0].result==ActionLifecycle::failed);
}

TEST_CASE("A progress callback exception is converted to a failed action result")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    auto definition=std::make_shared<const ActionDefinition>("callback.exception",1,
        VariableActionDuration{[](const ActionProgressContext&) -> ActionProgressResult {
            throw std::runtime_error{"progress exception"};
        }},std::vector<std::string>{"mind"});
    const auto request=pipeline.actions().request_action(ActorId{1},definition);
    tick(runtime);
    const auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(result->lifecycle==ActionLifecycle::failed);
    REQUIRE(result->terminal_reason=="progress exception");
}

TEST_CASE("Time-skip cancellation preserves already committed action progress")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("cancel.skip",10));
    TimeSkipController controller{runtime,pipeline};
    int probes=0;
    const auto result=controller.execute(
        make_time_skip_request(0,5,TimeSkipUnit::seconds),
        [&probes]{return ++probes>1;});
    REQUIRE(result.status==TimeSkipStatus::cancelled);
    REQUIRE(world.world_clock().now()==1);
    const auto view=pipeline.actions().find(*request.action_id);
    REQUIRE(view->lifecycle==ActionLifecycle::running);
    REQUIRE(view->progress==1);
    REQUIRE(view->last_processed_tick==1);
}

TEST_CASE("Terminal action outbox entries are rolled back with a failed pipeline phase")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world,scheduler,handlers};
    bool fail=true;
    pipeline.register_system({"test.terminal.rollback",TickPhase::post_simulation_events,0},
        [&fail](const TickContext&){
            return fail?PipelineOperationResult::failure("injected"):PipelineOperationResult::success();
        });
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("terminal.rollback",1));
    static_cast<void>(runtime.accumulate_elapsed(16'666'667ns));
    REQUIRE_THROWS_AS(runtime.step_one_tick(),std::runtime_error);
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::accepted);
    REQUIRE(pipeline.actions().drain_terminal_events().empty());
    fail=false;
    REQUIRE(runtime.step_one_tick());
    const auto events=pipeline.actions().drain_terminal_events();
    REQUIRE(events.size()==1);
    REQUIRE(events[0].result==ActionLifecycle::completed);
}

TEST_CASE("An unregistered actor produces an explicit failed action result")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("stale.actor",3));
    pipeline.actions().unregister_actor(ActorId{1}); tick(runtime);
    const auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(result->lifecycle==ActionLifecycle::failed); REQUIRE(result->terminal_reason=="actor_not_registered");
}

TEST_CASE("Callback reentrancy is rejected and callback errors become failed results")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    ActionSystem* actions=&pipeline.actions();
    auto definition=std::make_shared<const ActionDefinition>("callback",1,
        VariableActionDuration{[actions](const ActionProgressContext&){
            REQUIRE_THROWS_AS(actions->request_action(ActorId{1},fixed("nested",1)),std::logic_error);
            return ActionProgressResult::failure("callback_failed");
        }},std::vector<std::string>{"mind"});
    const auto request=pipeline.actions().request_action(ActorId{1},definition); tick(runtime);
    const auto result=pipeline.actions().find(*request.action_id);
    REQUIRE(result->lifecycle==ActionLifecycle::failed); REQUIRE(result->terminal_reason=="callback_failed");
}

TEST_CASE("Normal tick execution and time skip use equivalent action progress")
{
    const auto run=[](bool skip){
        WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
        EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
        SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
        auto definition=std::make_shared<const ActionDefinition>("equivalent",1,
            VariableActionDuration{[](const ActionProgressContext& c){
                const auto next=c.current_progress+1; return ActionProgressResult::success(next,next==4);
            }},std::vector<std::string>{"mind"});
        const auto request=pipeline.actions().request_action(ActorId{1},definition);
        if(skip){TimeSkipController controller{runtime,pipeline};
            const auto result=controller.execute(TimeSkipRequest{0,4,"test"});
            REQUIRE(result.status==TimeSkipStatus::completed);
        } else {static_cast<void>(runtime.accumulate_elapsed(66'666'668ns));
            for(int i=0;i<4;++i) REQUIRE(runtime.step_one_tick());}
        return std::pair{world.world_clock().now(),pipeline.actions().find(*request.action_id)->lifecycle};
    };
    const auto normal=run(false),skipped=run(true);
    REQUIRE(normal==skipped); REQUIRE(normal.first==4); REQUIRE(normal.second==ActionLifecycle::completed);
}

TEST_CASE("Critical post-simulation events interrupt actions after action-phase progress")
{
    WorldInstance world{make_world_definition(),{}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    handlers.register_handler("critical.post",[](const TickContext&,const EventRecord&){
        return PipelineOperationResult::success();
    });
    ActionSystemPipeline pipeline{
        world,scheduler,handlers,{},
        [](const TickContext&,const EventRecord&){return true;}};
    pipeline.register_system(
        {"test.schedule-post-critical",TickPhase::actions_and_activities,1},
        [&scheduler](const TickContext& context){
            static_cast<void>(scheduler.schedule(
                context.target_tick,0,"critical.post",{},context.previous_tick));
            return PipelineOperationResult::success();
        });
    SimulationRuntime runtime{world.world_clock(),pipeline};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("post.interrupt",5));
    tick(runtime);
    const auto view=pipeline.actions().find(*request.action_id);
    REQUIRE(view->lifecycle==ActionLifecycle::interrupted);
    REQUIRE(view->last_processed_tick==1);
    const auto events=pipeline.actions().drain_terminal_events();
    REQUIRE(events.size()==1);
    REQUIRE(events[0].result==ActionLifecycle::interrupted);
    REQUIRE(events[0].terminal_tick==1);
}

TEST_CASE("Critical time-skip interruption retains the last committed action tick")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    static_cast<void>(scheduler.schedule(3,0,"critical",{},0));
    EventHandlerRegistry handlers;
    handlers.register_handler("critical",[](const TickContext&,const EventRecord&){return PipelineOperationResult::success();});
    ActionSystemPipeline pipeline{world,scheduler,handlers,{},
        [](const TickContext&,const EventRecord&){return true;}};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("long.skip",20));
    TimeSkipController controller{runtime,pipeline};
    const auto result=controller.execute(make_time_skip_request(0,10,TimeSkipUnit::seconds));
    REQUIRE(result.status==TimeSkipStatus::interrupted_by_critical_event);
    REQUIRE(world.world_clock().now()==3);
    const auto view=pipeline.actions().find(*request.action_id);
    REQUIRE(view->lifecycle==ActionLifecycle::interrupted); REQUIRE(view->last_processed_tick==3);
}

TEST_CASE("Fixed action target tick is exposed as a time-skip segment boundary")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("boundary",2));
    REQUIRE(pipeline.next_scheduled_tick()==2);
    TimeSkipController controller{runtime,pipeline};
    const auto result=controller.execute(make_time_skip_request(0,3,TimeSkipUnit::seconds));
    REQUIRE(result.status==TimeSkipStatus::completed); REQUIRE(world.world_clock().now()==180);
    const auto view=pipeline.actions().find(*request.action_id);
    REQUIRE(view->lifecycle==ActionLifecycle::completed); REQUIRE(view->last_processed_tick==2);
}

TEST_CASE("Pause prevents action progress and does not consume a queued action")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    SimulationRuntime runtime{world.world_clock(),pipeline}; pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(ActorId{1},fixed("paused",1));
    runtime.set_paused(true); static_cast<void>(runtime.accumulate_elapsed(1s));
    REQUIRE_FALSE(runtime.step_one_tick()); REQUIRE(world.world_clock().now()==0);
    REQUIRE(pipeline.actions().find(*request.action_id)->lifecycle==ActionLifecycle::accepted);
}

TEST_CASE("WorldTick maximum duration remains representable at tick zero")
{
    WorldInstance world{make_world_definition(),{}}; SimulationScheduler scheduler;
    EventHandlerRegistry handlers; ActionSystemPipeline pipeline{world,scheduler,handlers};
    pipeline.actions().register_actor(ActorId{1});
    const auto request=pipeline.actions().request_action(
        ActorId{1},fixed("maximum",std::numeric_limits<WorldTick>::max()));
    REQUIRE(request.accepted); REQUIRE(request.action_id->value==1);
    REQUIRE(pipeline.actions().find(*request.action_id)->target_tick==std::numeric_limits<WorldTick>::max());
}


TEST_CASE("ActionSystem continuation restores definitions through the registry")
{
    auto world_definition = make_world_definition();
    WorldInstance original_world{world_definition, {}};
    ActionSystem original{original_world};
    original.register_actor(ActorId{41});
    auto definition = fixed("persisted.action", 8);
    const auto accepted = original.request_action(ActorId{41}, definition,
        ActionPayload{1, {std::byte{0x31}}});
    REQUIRE(accepted.accepted);
    REQUIRE(original.request_cancel(*accepted.action_id, "save_boundary"));
    const auto snapshot = ActionSystemPersistence::snapshot(original);
    REQUIRE(snapshot.instances.size() == 1);
    REQUIRE(snapshot.commands.size() == 1);

    WorldInstance restored_world{world_definition, {}};
    ActionSystem restored{restored_world};
    ActionDefinitionRegistry registry;
    registry.register_definition(definition);
    ActionSystemPersistence::restore(restored, snapshot, registry);
    const auto restored_view = restored.find(*accepted.action_id);
    REQUIRE(restored_view.has_value());
    REQUIRE(restored_view->definition_id == "persisted.action");
    REQUIRE(restored_view->payload.bytes == std::vector<std::byte>{std::byte{0x31}});
    REQUIRE(ActionSystemPersistence::snapshot(restored).commands.size() == 1);
}

TEST_CASE("ActionSystem continuation rejects missing definitions without mutating staging")
{
    auto world_definition = make_world_definition();
    WorldInstance original_world{world_definition, {}};
    ActionSystem original{original_world};
    original.register_actor(ActorId{7});
    const auto accepted = original.request_action(ActorId{7}, fixed("missing.definition", 3));
    REQUIRE(accepted.accepted);
    const auto snapshot = ActionSystemPersistence::snapshot(original);
    WorldInstance staging_world{world_definition, {}};
    ActionSystem staging{staging_world};
    ActionDefinitionRegistry empty_registry;
    REQUIRE_THROWS_AS(ActionSystemPersistence::restore(staging, snapshot, empty_registry),
        std::invalid_argument);
    REQUIRE(ActionSystemPersistence::snapshot(staging).instances.empty());
}


TEST_CASE("Action terminal outbox is restored and drained exactly once")
{
    auto definition = make_world_definition();
    WorldInstance world{definition, {}};
    SimulationScheduler scheduler;
    EventHandlerRegistry handlers;
    ActionSystemPipeline pipeline{world, scheduler, handlers};
    pipeline.actions().register_actor(ActorId{91});
    auto action_definition = fixed("outbox.persist", 1);
    const auto accepted = pipeline.actions().request_action(ActorId{91}, action_definition);
    REQUIRE(accepted.accepted);

    SimulationRuntime runtime{world.world_clock(), pipeline};
    tick(runtime);
    const auto state = ActionSystemPersistence::snapshot(pipeline.actions());
    REQUIRE(state.terminal_outbox.size() == 1);
    REQUIRE(state.terminal_outbox.front().result == ActionLifecycle::completed);

    WorldInstance restored_world{definition, {}};
    ActionSystemTestAccess::set_world_tick(restored_world, 1);
    ActionSystem restored{restored_world};
    ActionDefinitionRegistry registry;
    registry.register_definition(action_definition);
    ActionSystemPersistence::restore(restored, state, registry);

    const auto first_drain = restored.drain_terminal_events();
    REQUIRE(first_drain.size() == 1);
    REQUIRE(first_drain.front().action == *accepted.action_id);
    REQUIRE(restored.drain_terminal_events().empty());
}
