#include "eldoria/simulation/persistence/save_game.hpp"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>
using namespace eldoria::simulation;
using namespace eldoria::simulation::persistence;
namespace { SaveGame sample(){SaveGame s;s.calendar_definition_id="eldoria.standard";s.world_tick=120;s.runtime.pending_ticks=4;s.runtime.fractional_tick_numerator=123;s.pending_events.push_back({1,{130,-2,3},"world.spawn",1,{std::byte{0x42}}});s.rng_streams.push_back({"world.main","pcg32-xsh-rr-v1",9,3});s.actions.actors.push_back({ActorId{8},true});s.actions.instances.push_back({ActionId{1},ActorId{8},"test.action",1,ActionPayload{1,{std::byte{0x55}}},ActionLifecycle::running,0,5,1,2,{}});s.actions.next_action_id=2;s.participants.push_back({"world.extra",1,true,{std::byte{0x11}}});return s;} }
TEST_CASE("Canonical save data round trips and re-encodes identically"){auto a=encode(sample());auto b=decode(a);REQUIRE(encode(b)==a);REQUIRE(b.world_tick==120);REQUIRE(b.producer_version==ELDORIA_VERSION);REQUIRE(b.pending_events.size()==1);REQUIRE(b.rng_streams.front().state==9);REQUIRE(b.actions.instances.size()==1);REQUIRE(b.actions.instances.front().payload.bytes.front()==std::byte{0x55});}
TEST_CASE("Save decoder rejects malformed, truncated, corrupted and future containers"){auto a=encode(sample());auto x=a;x[0]=std::byte{0};REQUIRE_THROWS_AS(decode(x),std::invalid_argument);x=a;x.back()^=std::byte{1};REQUIRE_THROWS_AS(decode(x),std::invalid_argument);x=a;x.pop_back();REQUIRE_THROWS_AS(decode(x),std::invalid_argument);x=a;x[8]=std::byte{2};REQUIRE_THROWS_AS(decode(x),std::invalid_argument);}
TEST_CASE("Save validation rejects duplicate events and invalid runtime carry"){auto s=sample();s.pending_events.push_back(s.pending_events.front());REQUIRE_THROWS_AS(encode(s),std::invalid_argument);s=sample();s.runtime.fractional_tick_numerator=1000000000ULL;REQUIRE_THROWS_AS(encode(s),std::invalid_argument);}
TEST_CASE("Atomic save writes and replaces a valid file"){auto p=std::filesystem::temp_directory_path()/"eldoria-stage8-save-test.bin";std::error_code ec;std::filesystem::remove(p,ec);write_atomic(p,sample());REQUIRE(read_file(p).world_tick==120);auto invalid=sample();invalid.runtime.fractional_tick_numerator=1000000000ULL;REQUIRE_THROWS(write_atomic(p,invalid));REQUIRE(read_file(p).world_tick==120);auto s=sample();s.world_tick=240;s.pending_events.front().order.scheduled_tick=250;write_atomic(p,s);REQUIRE(read_file(p).world_tick==240);std::filesystem::remove(p,ec);}


TEST_CASE("Save strings reject invalid UTF-8")
{
    auto save = sample();
    save.runtime.faulted = true;
    save.runtime.fault_message = std::string(2, ' ');
    save.runtime.fault_message[0] = static_cast<char>(0xC0);
    save.runtime.fault_message[1] = static_cast<char>(0xAF);
    REQUIRE_THROWS_AS(encode(save), std::invalid_argument);
}


TEST_CASE("Version one golden binary fixture remains readable and canonical")
{
    const auto path = std::string{ELDORIA_SOURCE_DIR}
        + "/tests/fixtures/save-v1-golden.eldsave";
    std::ifstream input{path, std::ios::binary};
    REQUIRE(input.good());
    const std::vector<char> raw{
        std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
    std::vector<std::byte> bytes;
    bytes.reserve(raw.size());
    for (const unsigned char value : raw) bytes.push_back(static_cast<std::byte>(value));
    const auto save = decode(bytes);
    REQUIRE(save.producer_version == "0.1.0");
    REQUIRE(save.calendar_definition_id == "eldoria.standard");
    REQUIRE(save.calendar_year == 2500);
    REQUIRE(save.world_tick == 0);
    REQUIRE(encode(save) == bytes);
}


TEST_CASE("Non-throwing persistence APIs expose structured error codes")
{
    const auto missing = std::filesystem::temp_directory_path()
        / "eldoria-stage8-structured-missing.save";
    const auto read = try_read_file(missing);
    REQUIRE_FALSE(read.status.succeeded());
    REQUIRE(read.status.code == PersistenceErrorCode::io_failure);

    auto invalid = sample();
    invalid.runtime.fractional_tick_numerator = 1'000'000'000ULL;
    const auto write = try_write_atomic(missing, invalid);
    REQUIRE_FALSE(write.succeeded());
    REQUIRE(write.code == PersistenceErrorCode::invalid_save);
}
