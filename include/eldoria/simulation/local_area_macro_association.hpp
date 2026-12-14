#pragma once
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/world/geography_records.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
namespace eldoria::simulation {
struct MacroSampleKey final { world::WorldId world{}; std::uint64_t sample_index{0}; friend bool operator==(const MacroSampleKey&,const MacroSampleKey&)=default; };
struct LocalAreaWorldLink final { world::WorldId world{}; world::ContinentId continent{}; world::GeographicRegionId region{}; world::LocalAreaRecord local_area{}; };
struct MacroSampleExclusion final { std::uint64_t sample_index{0}; std::string reason_code; };
enum class MacroSampleDisposition : std::uint8_t { owned=1, excluded=2 };
struct MacroSampleAssociation final { MacroSampleKey key{}; MacroSampleDisposition disposition{MacroSampleDisposition::owned}; world::LocalAreaId owner{}; std::string exclusion_reason; };
struct LocalAreaMacroAssociation final { std::uint32_t schema_version{1}; world::WorldId world{}; std::vector<MacroSampleAssociation> entries; std::uint64_t canonical_hash{0}; };
namespace association_detail {
inline constexpr std::uint64_t offset=14695981039346656037ULL, prime=1099511628211ULL;
inline void byte(std::uint64_t& h,std::uint8_t b) noexcept {h^=b;h*=prime;}
template<class T> inline void le(std::uint64_t& h,T v) noexcept {using U=std::make_unsigned_t<T>;auto u=static_cast<U>(v);for(std::size_t i=0;i<sizeof(T);++i)byte(h,static_cast<std::uint8_t>(u>>(8U*i)));}
inline void str(std::uint64_t& h,std::string_view s) noexcept {le(h,static_cast<std::uint64_t>(s.size()));for(unsigned char c:s)byte(h,c);}
inline std::uint64_t hash(const LocalAreaMacroAssociation& a,const generation::MacroGeography& g) noexcept {
 auto h=offset;le(h,a.schema_version);le(h,a.world.value);le(h,g.seed);le(h,g.schema_version);le(h,g.generation_configuration_schema_version);le(h,g.macro_configuration_schema_version);le(h,g.columns);le(h,g.rows);le(h,g.world_bounds.min.x);le(h,g.world_bounds.min.y);le(h,g.world_bounds.max.x);le(h,g.world_bounds.max.y);le(h,static_cast<std::uint64_t>(a.entries.size()));
 for(const auto& e:a.entries){le(h,e.key.sample_index);byte(h,static_cast<std::uint8_t>(e.disposition));le(h,e.owner.value);str(h,e.exclusion_reason);}return h;
}
}
[[nodiscard]] inline core::Result<LocalAreaMacroAssociation> build_local_area_macro_association(
 const world::WorldDefinition& geo_world,const generation::MacroGeography& geography,
 std::vector<LocalAreaWorldLink> areas,std::vector<MacroSampleExclusion> exclusions={}) {
 using namespace association_detail;
 auto wv=world::validate_world_definition(geo_world);if(!wv)return core::Result<LocalAreaMacroAssociation>::failure(wv.error());
 auto gv=geography.validate();if(!gv)return core::Result<LocalAreaMacroAssociation>::failure(gv.error());
 const auto& b=geography.world_bounds;
 if(geography.world_id!=geo_world.id||b.min.x!=geo_world.bounds.min.x||b.min.y!=geo_world.bounds.min.y||b.max.x!=geo_world.bounds.max.x||b.max.y!=geo_world.bounds.max.y)
  return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_argument,"MacroGeography/geographic WorldDefinition mismatch"});
 std::sort(areas.begin(),areas.end(),[](const auto& x,const auto& y){return x.local_area.id.value<y.local_area.id.value;});
 for(std::size_t i=0;i<areas.size();++i){const auto& a=areas[i];if(a.world!=geo_world.id||!a.continent||!a.region||!a.local_area.id||!a.local_area.parent_id||!a.local_area.bounds.valid()||!geo_world.bounds.contains_bounds(a.local_area.bounds))
  return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_argument,"Invalid/foreign LocalArea ancestor, identity or bounds"});
  if(i&&areas[i-1].local_area.id==a.local_area.id)return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_state,"Duplicate LocalAreaId"});
  for(std::size_t j=0;j<i;++j)if(a.local_area.bounds.overlaps(areas[j].local_area.bounds))return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_state,"Overlapping LocalArea ownership bounds"});
 }
 const auto count=static_cast<std::uint64_t>(geography.columns)*geography.rows;if(!count||count!=geography.samples.size())return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_state,"Macro sample dimensions/count mismatch"});
 std::sort(exclusions.begin(),exclusions.end(),[](const auto& x,const auto& y){return x.sample_index<y.sample_index;});
 for(std::size_t i=0;i<exclusions.size();++i)if(exclusions[i].sample_index>=count||exclusions[i].reason_code.empty()||(i&&exclusions[i-1].sample_index==exclusions[i].sample_index))return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_argument,"Invalid/duplicate explicit exclusion"});
 LocalAreaMacroAssociation out;out.world=geo_world.id;out.entries.reserve(static_cast<std::size_t>(count));std::size_t ex=0;
 for(std::uint64_t index=0;index<count;++index){auto sb=geography.sample_bounds(static_cast<std::uint32_t>(index%geography.columns),static_cast<std::uint32_t>(index/geography.columns));if(!sb)return core::Result<LocalAreaMacroAssociation>::failure(sb.error());
  const MacroSampleExclusion* excluded=ex<exclusions.size()&&exclusions[ex].sample_index==index?&exclusions[ex++]:nullptr;std::vector<world::LocalAreaId> owners;bool partial=false;
  for(const auto& a:areas){if(a.local_area.bounds.contains_bounds(sb.value()))owners.push_back(a.local_area.id);else if(a.local_area.bounds.overlaps(sb.value()))partial=true;}
  if(excluded){if(!owners.empty()||partial)return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_state,"Exclusion conflicts with LocalArea coverage"});out.entries.push_back({{geo_world.id,index},MacroSampleDisposition::excluded,{},excluded->reason_code});}
  else {if(partial)return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_state,"Macro sample straddles LocalArea boundary"});if(owners.empty())return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::out_of_range,"Unmapped sample requires explicit exclusion"});if(owners.size()!=1)return core::Result<LocalAreaMacroAssociation>::failure({core::ErrorCode::invalid_state,"Duplicate sample ownership"});out.entries.push_back({{geo_world.id,index},MacroSampleDisposition::owned,owners.front(),{}});}
 }
 out.canonical_hash=hash(out,geography);return core::Result<LocalAreaMacroAssociation>::success(std::move(out));
}
} // namespace eldoria::simulation
