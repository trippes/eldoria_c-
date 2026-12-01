#pragma once
#include "eldoria/simulation/deterministic_rng.hpp"
#include "eldoria/simulation/persistence/save_game.hpp"
#include <map>
#include <stdexcept>
namespace eldoria::simulation::persistence {
/// Owns explicitly named deterministic streams; no process-global RNG is captured.
class DeterministicRngStreamRegistry final {
public:
 void register_stream(std::string id,std::uint64_t seed,std::uint64_t stream_id=0){
  validate_id(id);if(!streams_.emplace(std::move(id),DeterministicRng{seed,stream_id}).second)
   throw std::logic_error("Duplicate deterministic RNG stream ID");
 }
 [[nodiscard]] DeterministicRng& at(const std::string&id){
  auto it=streams_.find(id);if(it==streams_.end())throw std::out_of_range("Unknown deterministic RNG stream");return it->second;
 }
 [[nodiscard]] const DeterministicRng& at(const std::string&id)const{
  auto it=streams_.find(id);if(it==streams_.end())throw std::out_of_range("Unknown deterministic RNG stream");return it->second;
 }
 void restore(const std::vector<RngState>& states){
  if(states.size()>maximum_records)throw std::invalid_argument("Too many RNG streams");
  std::map<std::string,DeterministicRng,std::less<>> staging;
  for(const auto&s:states){
   validate_id(s.stream_id);
   if(s.algorithm_version!=DeterministicRng::algorithm_version)
    throw PersistenceException(PersistenceErrorCode::incompatible_content,"Unsupported RNG algorithm: "+s.algorithm_version);
   if(!staging.emplace(s.stream_id,DeterministicRng::from_state({s.state,s.increment})).second)
    throw std::invalid_argument("Duplicate RNG stream ID");
  }
  streams_.swap(staging);
 }
 [[nodiscard]] std::vector<RngState> snapshot()const{
  std::vector<RngState> result;result.reserve(streams_.size());
  for(const auto&[id,rng]:streams_){const auto state=rng.state();result.push_back({id,DeterministicRng::algorithm_version,state.state,state.increment});}
  return result;
 }
private:
 static void validate_id(const std::string&id){
  if(id.empty())throw std::invalid_argument("RNG stream ID cannot be empty");
  for(unsigned char c:id)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))
   throw std::invalid_argument("RNG stream ID must be a stable ASCII identifier");
 }
 std::map<std::string,DeterministicRng,std::less<>> streams_;
};
} // namespace eldoria::simulation::persistence
