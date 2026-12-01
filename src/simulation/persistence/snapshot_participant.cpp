#include "eldoria/simulation/persistence/snapshot_participant.hpp"
#include <set>
#include <stdexcept>
namespace eldoria::simulation::persistence {
namespace {
void validate_id(std::string_view id){
 if(id.empty())throw std::invalid_argument("Participant ID cannot be empty");
 for(unsigned char c:id)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))
  throw std::invalid_argument("Participant ID must be a stable ASCII identifier");
}
}
void SnapshotParticipantRegistry::register_factory(std::string id,Factory factory){
 validate_id(id);if(!factory)throw std::invalid_argument("Participant factory is empty");
 if(!factories_.emplace(std::move(id),std::move(factory)).second)throw std::logic_error("Duplicate participant factory");
}
RestoredParticipants SnapshotParticipantRegistry::restore(const std::vector<ParticipantState>&states)const{
 if(states.size()>maximum_records)throw std::invalid_argument("Too many participant records");
 RestoredParticipants result;std::set<std::string> seen;
 for(const auto&state:states){
  validate_id(state.participant_id);
  if(!state.schema_version||state.payload.size()>maximum_payload_size||!seen.insert(state.participant_id).second)
   throw std::invalid_argument("Invalid or duplicate participant record");
  const auto factory=factories_.find(state.participant_id);
  if(factory==factories_.end()){
   if(state.required)throw PersistenceException(PersistenceErrorCode::incompatible_content,"Required participant factory is unavailable: "+state.participant_id);
   result.opaque_optional.push_back(state);continue;
  }
  auto participant=factory->second(state.schema_version,state.payload);
  if(!participant||participant->participant_id()!=state.participant_id
    ||participant->schema_version()!=state.schema_version)
   throw std::invalid_argument("Participant factory returned incompatible staging state: "+state.participant_id);
  result.active.push_back(std::move(participant));
 }
 return result;
}
std::vector<ParticipantState> SnapshotParticipantRegistry::capture(
 const std::vector<std::unique_ptr<SnapshotParticipant>>&participants)const{
 if(participants.size()>maximum_records)throw std::invalid_argument("Too many snapshot participants");
 std::vector<ParticipantState> result;std::set<std::string> seen;
 for(const auto&participant:participants){
  if(!participant)throw std::logic_error("Null snapshot participant");
  const auto id=participant->participant_id();validate_id(id);
  const auto version=participant->schema_version();if(!version||!seen.insert(std::string{id}).second)
   throw std::logic_error("Invalid or duplicate live snapshot participant");
  auto payload=participant->capture_state();if(payload.size()>maximum_payload_size)
   throw std::length_error("Snapshot participant payload exceeds limit");
  result.push_back({std::string{id},version,true,std::move(payload)});
 }
 return result;
}
} // namespace eldoria::simulation::persistence
