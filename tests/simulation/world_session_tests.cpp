#include "eldoria/simulation/persistence/world_session.hpp"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
namespace {
using namespace eldoria::simulation;
using namespace eldoria::simulation::persistence;
std::shared_ptr<const WorldDefinition> definition(){
 const std::string path=std::string{ELDORIA_SOURCE_DIR}+"/content/calendars/eldoria.standard.v1.calendar";
 std::ifstream in{path};if(!in)throw std::runtime_error("Cannot read standard calendar");
 return std::make_shared<const WorldDefinition>(load_world_calendar_definition(in));
}
SaveGame initial_save(){
 SaveGame s;s.calendar_definition_id="eldoria.standard";s.calendar_definition_version=1;
 s.world_tick=0;s.calendar_year=2500;s.month=3;s.day=4;return s;
}
}
TEST_CASE("WorldSession restore stages the complete clock runtime scheduler and action system"){
 auto handlers=EventHandlerRegistry{};auto actions=ActionDefinitionRegistry{};
 auto session=WorldSession::restore(definition(),initial_save(),handlers,actions);
 REQUIRE(session->world().world_clock().now()==0);
 REQUIRE(session->world().calendar_epoch().year==2500);
 REQUIRE(session->runtime().pending_ticks()==0);
 REQUIRE(session->scheduler().phase()==EventSchedulingPhase::outside_tick);
 REQUIRE(session->snapshot().calendar_definition_id=="eldoria.standard");
}
TEST_CASE("WorldSessionSlot retains the active session when loading fails"){
 const auto path=std::filesystem::temp_directory_path()/"eldoria-stage8-session.save";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 WorldSessionSlot slot;slot.load(path,definition(),{},{}); // File is intentionally absent.
 REQUIRE(slot.get()==nullptr);
}
TEST_CASE("WorldSessionSlot atomically replaces only after a valid staged load"){
 const auto path=std::filesystem::temp_directory_path()/"eldoria-stage8-session-atomic.save";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 auto save=initial_save();write_atomic(path,save);
 WorldSessionSlot slot;slot.load(path,definition(),{},{});
 auto* previous=slot.get();REQUIRE(previous!=nullptr);
 auto invalid=save;invalid.calendar_definition_id="different.calendar";
 write_atomic(path,invalid);
 REQUIRE_THROWS_AS(slot.load(path,definition(),{},{}),std::invalid_argument);
 REQUIRE(slot.get()==previous);
 REQUIRE(slot.get()->world().definition().calendar_definition().id=="eldoria.standard");
 std::filesystem::remove(path,ignored);
}
