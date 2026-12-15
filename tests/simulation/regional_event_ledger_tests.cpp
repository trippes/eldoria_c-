#include "eldoria/simulation/persistence/regional_lifecycle_participant.hpp"
#include "eldoria/simulation/persistence/world_session.hpp"
#include "eldoria/simulation/regional_event_ledger.hpp"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
using namespace eldoria::simulation;
using namespace eldoria::simulation::persistence;
namespace
{
RegionalEventMetadata event(std::uint64_t id, RegionalEventImportance importance,
                            std::uint64_t tick, std::uint64_t sequence)
{
    RegionalEventMetadata e;
    e.id = EventId{id};
    e.world = eldoria::world::WorldId{7};
    e.local_area = eldoria::world::LocalAreaId{3};
    e.world_tick = tick;
    e.scheduler_priority = importance == RegionalEventImportance::critical ? -100 : 0;
    e.calendar_day = 2;
    e.has_calendar_day = true;
    e.event_type = "ecology.population.changed";
    e.producer_system_id = "eldoria.ecology";
    e.consumer_system_id = "eldoria.notifications";
    e.schema_version = 1;
    e.importance = importance;
    e.deterministic_sequence = sequence;
    e.payload = {std::byte{0x2A}};
    return e;
}
std::shared_ptr<const WorldDefinition> calendar_definition()
{
    const auto path = std::filesystem::path{ELDORIA_SOURCE_DIR} /
                      "content/calendars/eldoria.standard.v1.calendar";
    std::ifstream input{path};
    if (!input)
        throw std::runtime_error{"calendar asset missing"};
    return std::make_shared<const WorldDefinition>(load_world_calendar_definition(input));
}
SaveGame initial_save()
{
    SaveGame save;
    save.calendar_definition_id = "eldoria.standard";
    save.calendar_definition_version = 1;
    save.world_tick = 0;
    save.calendar_year = 2500;
    save.month = 1;
    save.day = 1;
    return save;
}
} // namespace
TEST_CASE(
    "Regional event ledger enforces canonical ordering, receipts, idempotency and backpressure")
{
    RegionalEventLedger ledger{eldoria::world::WorldId{7}, 3};
    REQUIRE(ledger.enqueue(event(1, RegionalEventImportance::important, 10, 1)));
    REQUIRE(ledger.enqueue(event(2, RegionalEventImportance::critical, 10, 2)));
    REQUIRE(ledger.enqueue(event(3, RegionalEventImportance::important, 9, 3)));
    auto pending = ledger.pending_events();
    REQUIRE(pending.size() == 3);
    CHECK(pending[0].id.value == 3);
    CHECK(pending[1].id.value == 2);
    CHECK(pending[2].id.value == 1);
    RegionalEventReceipt receipt{EventId{2}, "eldoria.notifications", 11, 0xABC};
    REQUIRE(ledger.record_receipt(receipt));
    REQUIRE(ledger.record_receipt(receipt));
    CHECK(ledger.has_receipt(EventId{2}, "eldoria.notifications"));
    auto conflict = receipt;
    conflict.result_hash = 9;
    CHECK_FALSE(ledger.record_receipt(conflict));
    CHECK(ledger.pending_events().size() == 2);
    CHECK_FALSE(ledger.is_critical_event(EventId{2}));
    CHECK_FALSE(ledger.enqueue(event(4, RegionalEventImportance::critical, 12, 4)));
}
TEST_CASE("Regional event ledger snapshot round-trips pending events and durable receipts")
{
    RegionalEventLedger original{eldoria::world::WorldId{7}, 8};
    REQUIRE(original.enqueue(event(11, RegionalEventImportance::critical, 60, 100)));
    REQUIRE(original.enqueue(event(12, RegionalEventImportance::important, 61, 101)));
    REQUIRE(original.record_receipt({EventId{11}, "eldoria.notifications", 62, 0x1234}));
    auto restored = RegionalEventLedger::deserialize(original.serialize());
    CHECK(restored.canonical_hash() == original.canonical_hash());
    CHECK(restored.pending_events().size() == 1);
    CHECK(restored.has_receipt(EventId{11}, "eldoria.notifications"));
}
TEST_CASE("Regional event ledger participant survives WorldSession save and staged restore")
{
    auto definition = calendar_definition();
    auto session = WorldSession::restore(definition, initial_save(), EventHandlerRegistry{},
                                         ActionDefinitionRegistry{});
    auto ledger = std::make_shared<RegionalEventLedger>(eldoria::world::WorldId{7}, 8);
    REQUIRE(ledger->enqueue(event(21, RegionalEventImportance::critical, 5, 200)));
    REQUIRE(ledger->record_receipt({EventId{21}, "eldoria.notifications", 6, 0xBEEF}));
    REQUIRE(session->register_snapshot_participant(
        std::make_unique<RegionalEventLedgerParticipant>(ledger)));
    const auto path = std::filesystem::temp_directory_path() / "eldoria_gy09_event_ledger.save";
    write_atomic(path, session->snapshot());
    SnapshotParticipantRegistry registry;
    register_regional_event_ledger_factory(registry);
    WorldSessionSlot restored;
    restored.load(path, definition, EventHandlerRegistry{}, ActionDefinitionRegistry{}, nullptr,
                  std::move(registry));
    const auto *participant = dynamic_cast<const RegionalEventLedgerParticipant *>(
        restored.get()->find_snapshot_participant(RegionalEventLedgerParticipant::id));
    REQUIRE(participant != nullptr);
    CHECK(participant->ledger()->canonical_hash() == ledger->canonical_hash());
    CHECK(participant->ledger()->has_receipt(EventId{21}, "eldoria.notifications"));
    std::filesystem::remove(path);
}

TEST_CASE("Regional lifecycle continuation persists through WorldSession restore")
{
    auto definition = calendar_definition();
    auto session = WorldSession::restore(definition, initial_save(), EventHandlerRegistry{},
                                         ActionDefinitionRegistry{});
    RegionalLifecycleRecord record;
    record.world = eldoria::world::WorldId{7};
    record.local_area = eldoria::world::LocalAreaId{3};
    REQUIRE(transition_region_to_remote(record, 60, 1, false));
    REQUIRE(begin_regional_catch_up(record, 180));
    auto manager = RegionalLifecycleManager::create(eldoria::world::WorldId{7}, {record});
    REQUIRE(manager);
    const auto expected_hash = manager.value().canonical_hash();
    REQUIRE(session->register_snapshot_participant(
        std::make_unique<RegionalLifecycleSnapshotParticipant>(std::move(manager.value()))));
    const auto path =
        std::filesystem::temp_directory_path() / "eldoria_gy09_lifecycle_continuation.save";
    write_atomic(path, session->snapshot());
    SnapshotParticipantRegistry registry;
    register_regional_lifecycle_factory(registry);
    WorldSessionSlot restored;
    restored.load(path, definition, EventHandlerRegistry{}, ActionDefinitionRegistry{}, nullptr,
                  std::move(registry));
    const auto *participant = dynamic_cast<const RegionalLifecycleSnapshotParticipant *>(
        restored.get()->find_snapshot_participant(RegionalLifecycleSnapshotParticipant::id));
    REQUIRE(participant != nullptr);
    CHECK(participant->manager().canonical_hash() == expected_hash);
    const auto *restored_record = participant->manager().find(eldoria::world::LocalAreaId{3});
    REQUIRE(restored_record != nullptr);
    CHECK(restored_record->state == RegionalLifecycleState::catching_up);
    CHECK(restored_record->next_catch_up_tick == 61);
    CHECK(restored_record->catch_up_target_tick == 180);
    std::filesystem::remove(path);
}

TEST_CASE("Tracked event scheduling rolls back scheduler allocation on ledger backpressure")
{
    RegionalEventLedger ledger{eldoria::world::WorldId{7}, 1};
    SimulationScheduler scheduler;
    EventPayload payload;
    payload.schema_version = 1;
    payload.bytes = {std::byte{0x11}};
    auto first = ledger.schedule_tracked_event(
        scheduler, 1, -100, "critical.world.event", payload, 0, eldoria::world::WorldId{7},
        eldoria::world::LocalAreaId{2}, "eldoria.world", "eldoria.notifications",
        RegionalEventImportance::critical, true, 1);
    REQUIRE(first);
    const auto before = scheduler.snapshot();
    CHECK(before.pending_events.size() == 1);
    CHECK(ledger.pending_events().size() == 1);

    auto second = ledger.schedule_tracked_event(
        scheduler, 2, -100, "critical.world.event", payload, 0, eldoria::world::WorldId{7},
        eldoria::world::LocalAreaId{2}, "eldoria.world", "eldoria.notifications",
        RegionalEventImportance::critical, true, 1);
    CHECK_FALSE(second);
    const auto after = scheduler.snapshot();
    CHECK(after.pending_events.size() == before.pending_events.size());
    CHECK(after.next_event_id == before.next_event_id);
    CHECK(after.next_sequence == before.next_sequence);
    CHECK(ledger.pending_events().size() == 1);
}
