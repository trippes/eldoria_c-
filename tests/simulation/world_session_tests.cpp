#include "eldoria/simulation/persistence/world_session.hpp"
#include "eldoria/simulation/persistence/snapshot_participant.hpp"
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

class ByteParticipant final : public SnapshotParticipant {
public:
 explicit ByteParticipant(std::byte value):value_{value}{}
 std::string_view participant_id() const noexcept override{return "test.byte-state";}
 std::uint32_t schema_version() const noexcept override{return 1;}
 std::vector<std::byte> capture_state() const override{return {value_};}
private: std::byte value_;
};

SaveGame initial_save(){
 SaveGame s;s.calendar_definition_id="eldoria.standard";s.calendar_definition_version=1;
 s.world_tick=0;s.calendar_year=2500;s.month=3;s.day=4;return s;
}
}
TEST_CASE("WorldSession rejects invalid SaveGame schema before staging")
{
    auto save = initial_save();
    save.schema = schema_version + 1;
    REQUIRE_THROWS_AS(WorldSession::restore(definition(), save, {}, {}),
        PersistenceException);

    save = initial_save();
    save.producer_version.clear();
    REQUIRE_THROWS_AS(WorldSession::restore(definition(), save, {}, {}),
        std::invalid_argument);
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
TEST_CASE("WorldSessionSlot rejects a missing save without creating an active session"){
 const auto path=std::filesystem::temp_directory_path()/"eldoria-stage8-session.save";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 WorldSessionSlot slot;REQUIRE_THROWS(slot.load(path,definition(),{},{}));
 REQUIRE(slot.get()==nullptr);
}
TEST_CASE("WorldSessionSlot atomically replaces only after a valid staged load"){
 const auto path=std::filesystem::temp_directory_path()/"eldoria-stage8-session-atomic.save";
 std::error_code ignored;std::filesystem::remove(path,ignored);
 auto save=initial_save();write_atomic(path,save);
 WorldSessionSlot slot;slot.load(path,definition(),{},{});
 auto* previous=slot.get();REQUIRE(previous!=nullptr);
 const auto saved_copy=std::filesystem::temp_directory_path()/"eldoria-stage8-session-copy.save";
 slot.save(saved_copy);REQUIRE(read_file(saved_copy).world_tick==0);std::filesystem::remove(saved_copy,ignored);
 auto invalid=save;invalid.calendar_definition_id="different.calendar";
 write_atomic(path,invalid);
 REQUIRE_THROWS_AS(slot.load(path,definition(),{},{}),std::invalid_argument);
 REQUIRE(slot.get()==previous);
 REQUIRE(slot.get()->world().definition().calendar_definition().id=="eldoria.standard");
 std::filesystem::remove(path,ignored);
}


TEST_CASE("WorldSession rejects a pending event whose handler is unavailable")
{
    auto save = initial_save();
    save.pending_events.push_back({1, {1, 0, 0}, "world.spawn", 1, {}});
    save.scheduler_next_event_id = 2;
    save.scheduler_next_sequence = 1;
    REQUIRE_THROWS_AS(WorldSession::restore(definition(), save, {}, {}),
        std::invalid_argument);

    EventHandlerRegistry handlers;
    handlers.register_handler("world.spawn", 1,
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    auto restored = WorldSession::restore(definition(), save, handlers, {});
    REQUIRE(restored->scheduler().pending_events().size() == 1);
    REQUIRE(restored->snapshot().pending_events.front().event_type == "world.spawn");
}


TEST_CASE("Event handler registry rejects unsupported payload schema versions")
{
    EventHandlerRegistry handlers;
    handlers.register_handler("world.spawn", 2,
        [](const TickContext&, const EventRecord&) {
            return PipelineOperationResult::success();
        });
    REQUIRE(handlers.supports_schema("world.spawn", 2));
    REQUIRE_FALSE(handlers.supports_schema("world.spawn", 1));
    const EventRecord event{EventId{1}, {1, 0, 0}, "world.spawn", EventPayload{1, {}}};
    bool claimed = false;
    const auto result = handlers.dispatch(TickContext{0, 1}, {event},
        [&claimed](const TickContext&, const EventRecord&) { claimed = true; });
    REQUIRE_FALSE(result.succeeded);
    REQUIRE_FALSE(claimed);
}


TEST_CASE("Snapshot participant factories restore required providers into staging")
{
    auto save = initial_save();
    save.participants.push_back({"test.byte-state", 1, true, {std::byte{0x42}}});
    SnapshotParticipantRegistry registry;
    registry.register_factory("test.byte-state",
        [](std::uint32_t version, std::span<const std::byte> bytes)
            -> std::unique_ptr<SnapshotParticipant> {
            if (version != 1 || bytes.size() != 1) return {};
            return std::make_unique<ByteParticipant>(bytes.front());
        });
    auto session = WorldSession::restore(definition(), save, {}, {}, nullptr, registry);
    const auto saved_again = session->snapshot();
    REQUIRE(saved_again.participants.size() == 1);
    REQUIRE(saved_again.participants.front().required);
    REQUIRE(saved_again.participants.front().payload.front() == std::byte{0x42});
}

TEST_CASE("Unknown optional participants are preserved and unknown required ones reject load")
{
    auto save = initial_save();
    save.participants.push_back({"future.optional", 3, false, {std::byte{0x17}}});
    auto session = WorldSession::restore(definition(), save, {}, {});
    REQUIRE(session->snapshot().participants.front().participant_id == "future.optional");

    save.participants.front().required = true;
    REQUIRE_THROWS_AS(WorldSession::restore(definition(), save, {}, {}),
        std::invalid_argument);
}


TEST_CASE("Named RNG streams resume at the exact saved PCG32 continuation point")
{
    auto save = initial_save();
    save.rng_streams.push_back({"world.main", "pcg32-xsh-rr-v1", 42, 3});
    auto session = WorldSession::restore(definition(), save, {}, {});
    static_cast<void>(session->rng_stream("world.main").next_u32());
    const auto checkpoint = session->snapshot();
    auto restored = WorldSession::restore(definition(), checkpoint, {}, {});
    REQUIRE(restored->rng_stream("world.main").next_u32()
        == session->rng_stream("world.main").next_u32());
}

TEST_CASE("WorldSession rejects unsupported RNG algorithms during staging")
{
    auto save = initial_save();
    save.rng_streams.push_back({"world.main", "unknown-rng-v9", 42, 3});
    REQUIRE_THROWS_AS(WorldSession::restore(definition(), save, {}, {}),
        std::invalid_argument);
}


TEST_CASE("WorldSessionSlot non-throwing load reports I/O failure and preserves active state")
{
    const auto path = std::filesystem::temp_directory_path()
        / "eldoria-stage8-structured-slot.save";
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    WorldSessionSlot slot;
    const auto missing = slot.try_load(path, definition(), {}, {});
    REQUIRE(missing.code == PersistenceErrorCode::io_failure);
    REQUIRE(slot.get() == nullptr);

    write_atomic(path, initial_save());
    REQUIRE(slot.try_load(path, definition(), {}, {}).succeeded());
    auto* active = slot.get();
    auto incompatible = initial_save();
    incompatible.calendar_definition_id = "different.calendar";
    write_atomic(path, incompatible);
    const auto invalid = slot.try_load(path, definition(), {}, {});
    REQUIRE(invalid.code == PersistenceErrorCode::incompatible_content);
    REQUIRE(slot.get() == active);
    std::filesystem::remove(path, ignored);
}
