#include "eldoria/simulation/local_area_macro_association.hpp"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
using namespace eldoria;
static generation::MacroGeography valid_geo(){
 generation::MacroGeography g;g.world_id={1};g.world_bounds={{0,0},{8,4}};g.columns=2;g.rows=1;g.seed=77;g.samples.resize(2);
 g.samples[0].is_land=true;g.samples[0].landmass_id=1;g.samples[0].landmass_kind=generation::LandmassKind::major;g.samples[0].continent_id={1};g.samples[0].elevation=2;g.samples[0].downstream_sample_index=1;g.samples[0].drainage_terminal=generation::DrainageTerminal::ocean_outlet;
 g.samples[1].elevation=-1;g.continents.push_back({{1},1,{{0,0},{4,4}}});return g;
}
static world::WorldDefinition geo_world(){return {{1},{{0,0},{8,4}},{1,1}};}
static std::vector<simulation::LocalAreaWorldLink> areas(){
 return {{{1},{1},{1},{{1},{1},{{0,0},{4,4}}}},{{1},{1},{1},{{2},{1},{{4,0},{8,4}}}}};
}
TEST_CASE("GY09 association canonicalizes row-major ownership"){
 auto g=valid_geo();auto a=areas();auto result=simulation::build_local_area_macro_association(geo_world(),g,a);REQUIRE(result);REQUIRE(result.value().entries.size()==2);CHECK(result.value().entries[0].key.sample_index==0);CHECK(result.value().entries[0].owner.value==1);CHECK(result.value().entries[1].owner.value==2);
 std::reverse(a.begin(),a.end());auto shuffled=simulation::build_local_area_macro_association(geo_world(),g,a);REQUIRE(shuffled);CHECK(shuffled.value().canonical_hash==result.value().canonical_hash);
}
TEST_CASE("GY09 association rejects unmapped samples and accepts explicit exclusion"){
 auto g=valid_geo();auto a=areas();a.pop_back();auto bad=simulation::build_local_area_macro_association(geo_world(),g,a);REQUIRE_FALSE(bad);
 auto accepted=simulation::build_local_area_macro_association(geo_world(),g,a,{{1,"outside-simulation-scope"}});REQUIRE(accepted);CHECK(accepted.value().entries[1].disposition==simulation::MacroSampleDisposition::excluded);
}
