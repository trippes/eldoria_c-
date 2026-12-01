#pragma once
#include "eldoria/simulation/action_system.hpp"
#include "eldoria/simulation/persistence/persistence_error.hpp"
#include <map>
#include <set>
namespace eldoria::simulation {
enum class SavedActionCommandKind : std::uint8_t { cancel, interrupt };
struct SavedActionActor final { ActorId id; bool active{true}; };
struct SavedActionChannelCapacity final { ActorId actor; std::string channel; std::uint32_t capacity{1}; };
struct SavedActionInstance final {
 ActionId id; ActorId actor; std::string definition_id; std::uint32_t definition_version{1};
 ActionPayload payload; ActionLifecycle lifecycle{ActionLifecycle::accepted};
 core::time::WorldTick start_tick{0}; std::optional<core::time::WorldTick> target_tick;
 core::time::WorldTick last_processed_tick{0}; std::uint64_t progress{0}; std::string terminal_reason;
};
struct SavedActionCommand final { std::uint64_t sequence{0}; ActionId action; SavedActionCommandKind kind{SavedActionCommandKind::cancel}; std::string reason; };
struct ActionSystemSnapshot final {
 std::vector<SavedActionActor> actors;
 std::vector<SavedActionChannelCapacity> channel_capacities;
 std::vector<SavedActionInstance> instances;
 std::vector<SavedActionCommand> commands;
 std::vector<ActionTerminalEvent> terminal_outbox;
 std::uint64_t next_action_id{1}; bool action_ids_exhausted{false};
 std::uint64_t next_command_sequence{1}; bool command_sequences_exhausted{false};
};
class ActionDefinitionRegistry final {
public:
 void register_definition(std::shared_ptr<const ActionDefinition> definition) {
  if(!definition) throw std::invalid_argument("Cannot register an empty action definition");
  const auto key=std::pair{definition->id(),definition->definition_version()};
  if(!definitions_.emplace(key,std::move(definition)).second) throw std::logic_error("Duplicate action definition registry key");
 }
 [[nodiscard]] std::shared_ptr<const ActionDefinition> resolve(const std::string&id,std::uint32_t version) const {
  const auto it=definitions_.find({id,version});return it==definitions_.end()?nullptr:it->second;
 }
private: std::map<std::pair<std::string,std::uint32_t>,std::shared_ptr<const ActionDefinition>> definitions_;
};
/// Stages and validates a complete ActionSystem continuation before publishing it.
class ActionSystemPersistence final {
public:
 [[nodiscard]] static ActionSystemSnapshot snapshot(const ActionSystem& system) {
  if(system.prepared_||system.tick_checkpoint_) throw std::logic_error("ActionSystem snapshot requires a committed tick boundary");
  ActionSystemSnapshot out;
  for(const auto&[id,active]:system.actors_) out.actors.push_back({id,active});
  for(const auto&[actor,channels]:system.channel_capacities_) for(const auto&[channel,capacity]:channels) out.channel_capacities.push_back({actor,channel,capacity});
  for(const auto&[id,item]:system.instances_) out.instances.push_back({id,item.actor,item.definition->id(),item.definition->definition_version(),item.payload,item.lifecycle,item.start_tick,item.target_tick,item.last_processed_tick,item.progress,item.terminal_reason});
  for(const auto&command:system.commands_) out.commands.push_back({command.sequence,command.action,command.kind==ActionSystem::CommandKind::cancel?SavedActionCommandKind::cancel:SavedActionCommandKind::interrupt,command.reason});
  out.terminal_outbox=system.committed_terminal_events_;
  out.next_action_id=system.next_action_id_;out.action_ids_exhausted=system.action_ids_exhausted_;
  out.next_command_sequence=system.next_command_sequence_;out.command_sequences_exhausted=system.command_sequences_exhausted_;
  return out;
 }
 static void restore(ActionSystem& system,const ActionSystemSnapshot& state,const ActionDefinitionRegistry& registry) {
  if(system.prepared_||system.tick_checkpoint_||!system.actors_.empty()||!system.instances_.empty()||!system.commands_.empty()||!system.committed_terminal_events_.empty())
   throw std::logic_error("ActionSystem restore requires an empty staging system");
  if(state.actors.size()>100000||state.channel_capacities.size()>100000||state.instances.size()>100000||state.commands.size()>100000||state.terminal_outbox.size()>100000)
   throw std::invalid_argument("ActionSystem snapshot exceeds record limits");
  std::map<ActorId,bool> actors;
  for(const auto&a:state.actors) if(!a.id||!actors.emplace(a.id,a.active).second) throw std::invalid_argument("Invalid or duplicate saved actor");
  decltype(system.channel_capacities_) capacities;
  for(const auto&c:state.channel_capacities){auto a=actors.find(c.actor);if(a==actors.end()||!a->second||!detail::valid_action_identifier(c.channel)||!c.capacity||!capacities[c.actor].emplace(c.channel,c.capacity).second)throw std::invalid_argument("Invalid saved action channel capacity");}
  decltype(system.instances_) instances;
  std::uint64_t max_action=0;
  for(const auto&i:state.instances){
   if(!i.id||!i.actor||i.payload.schema_version==0||i.start_tick>i.last_processed_tick
    ||i.last_processed_tick>system.world_.world_clock().now())
    throw std::invalid_argument("Invalid saved action instance");
   auto actor=actors.find(i.actor);if(actor==actors.end()||(actor->second==false&&(i.lifecycle==ActionLifecycle::accepted||i.lifecycle==ActionLifecycle::running)))throw std::invalid_argument("Saved action actor reference is invalid");
   auto definition=registry.resolve(i.definition_id,i.definition_version);if(!definition||definition->payload_schema_version()!=i.payload.schema_version)throw persistence::PersistenceException(persistence::PersistenceErrorCode::incompatible_content,"Saved action definition is unavailable or incompatible");
   switch(i.lifecycle){case ActionLifecycle::accepted:case ActionLifecycle::running:case ActionLifecycle::completed:case ActionLifecycle::interrupted:case ActionLifecycle::cancelled:case ActionLifecycle::failed:break;default:throw std::invalid_argument("Invalid saved action lifecycle");}
   if(const auto*fixed=std::get_if<FixedActionDuration>(&definition->duration())){
    core::time::WorldTick expected{};
    if(!core::time::try_add(i.start_tick,fixed->ticks,expected)||i.target_tick!=expected)
     throw std::invalid_argument("Saved fixed action target tick mismatch");
    if(ActionSystem::is_active(i.lifecycle)&&expected<=system.world_.world_clock().now())
     throw std::invalid_argument("Active fixed action has an elapsed target tick");
   } else if(i.target_tick) {
    throw std::invalid_argument("Variable action cannot have a fixed target tick");
   }
   if(ActionSystem::is_active(i.lifecycle)&&!i.terminal_reason.empty())
    throw std::invalid_argument("Active action cannot have a terminal reason");
   if(!ActionSystem::is_active(i.lifecycle)&&i.terminal_reason.empty())
    throw std::invalid_argument("Terminal action must preserve its terminal reason");
   ActionSystem::Instance value{i.id,i.actor,std::move(definition),i.payload,i.lifecycle,i.start_tick,i.target_tick,i.last_processed_tick,i.progress,i.terminal_reason};
   if(!instances.emplace(i.id,std::move(value)).second)throw std::invalid_argument("Duplicate saved action ID");max_action=std::max(max_action,i.id.value);
  }
  if(!state.action_ids_exhausted&&(!state.next_action_id||state.next_action_id<=max_action))throw std::invalid_argument("Action ID counter would reuse an issued ID");
  std::vector<ActionSystem::Command> commands;std::set<std::uint64_t> sequences;std::uint64_t max_sequence=0;
  for(const auto&c:state.commands){if(c.kind!=SavedActionCommandKind::cancel&&c.kind!=SavedActionCommandKind::interrupt)throw std::invalid_argument("Invalid saved action command kind");auto i=instances.find(c.action);if(i==instances.end()||!ActionSystem::is_active(i->second.lifecycle)||!sequences.insert(c.sequence).second||c.reason.empty())throw std::invalid_argument("Invalid saved action command");commands.push_back({c.sequence,c.action,c.kind==SavedActionCommandKind::cancel?ActionSystem::CommandKind::cancel:ActionSystem::CommandKind::interrupt,c.reason});max_sequence=std::max(max_sequence,c.sequence);}
  if(!state.command_sequences_exhausted&&(!state.next_command_sequence||state.next_command_sequence<=max_sequence))throw std::invalid_argument("Action command sequence would be reused");
  std::vector<ActionTerminalEvent> outbox;std::set<ActionId> terminal_ids;
  for(const auto&e:state.terminal_outbox){if(e.result!=ActionLifecycle::completed&&e.result!=ActionLifecycle::interrupted&&e.result!=ActionLifecycle::cancelled&&e.result!=ActionLifecycle::failed)throw std::invalid_argument("Invalid saved terminal action result");auto i=instances.find(e.action);if(i==instances.end()||ActionSystem::is_active(i->second.lifecycle)||i->second.actor!=e.actor||i->second.definition->id()!=e.definition_id||i->second.definition->definition_version()!=e.definition_version||i->second.lifecycle!=e.result||i->second.terminal_reason!=e.reason
    ||i->second.payload.schema_version!=e.payload.schema_version
    ||i->second.payload.bytes!=e.payload.bytes||e.terminal_tick<i->second.start_tick
    ||e.terminal_tick>system.world_.world_clock().now()||!terminal_ids.insert(e.action).second)throw std::invalid_argument("Invalid or duplicate terminal action outbox record");outbox.push_back(e);}
  system.actors_.swap(actors);system.channel_capacities_.swap(capacities);system.instances_.swap(instances);system.commands_.swap(commands);system.committed_terminal_events_.swap(outbox);
  system.next_action_id_=state.next_action_id;system.action_ids_exhausted_=state.action_ids_exhausted;system.next_command_sequence_=state.next_command_sequence;system.command_sequences_exhausted_=state.command_sequences_exhausted;
 }
};
} // namespace eldoria::simulation
