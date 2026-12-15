#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/simulation/persistence/snapshot_participant.hpp"
#include "eldoria/simulation/scheduled_event_pipeline.hpp"
#include "eldoria/world/geography_records.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace eldoria::simulation
{

enum class RegionalEventImportance : std::uint8_t
{
    important,
    critical
};

struct RegionalEventMetadata final
{
    EventId id{};
    world::WorldId world{};
    world::LocalAreaId local_area{};
    std::uint64_t world_tick{0};
    std::int32_t scheduler_priority{0};
    std::uint64_t calendar_day{0};
    bool has_calendar_day{false};
    std::string event_type;
    std::string producer_system_id;
    std::string consumer_system_id;
    std::uint32_t schema_version{1};
    RegionalEventImportance importance{RegionalEventImportance::important};
    std::uint64_t deterministic_sequence{0};
    std::vector<std::byte> payload;
    [[nodiscard]] friend bool operator==(const RegionalEventMetadata &,
                                         const RegionalEventMetadata &) = default;
};

struct RegionalEventReceipt final
{
    EventId event_id{};
    std::string consumer_system_id;
    std::uint64_t delivered_world_tick{0};
    std::uint64_t result_hash{0};
    [[nodiscard]] friend bool operator==(const RegionalEventReceipt &,
                                         const RegionalEventReceipt &) = default;
};

namespace detail
{
inline bool is_stable_event_identifier(std::string_view value) noexcept
{
    if (value.empty())
        return false;
    for (const unsigned char c : value)
    {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '_' || c == '-'))
            return false;
    }
    return true;
}
class RegionalEventWriter final
{
  public:
    void u8(std::uint8_t value)
    {
        bytes_.push_back(static_cast<std::byte>(value));
    }
    void u32(std::uint32_t value)
    {
        for (unsigned i = 0; i < 4; ++i)
            u8(static_cast<std::uint8_t>(value >> (i * 8U)));
    }
    void u64(std::uint64_t value)
    {
        for (unsigned i = 0; i < 8; ++i)
            u8(static_cast<std::uint8_t>(value >> (i * 8U)));
    }
    void string(std::string_view value)
    {
        if (value.size() > 4096U)
            throw std::length_error("Regional event string exceeds limit");
        u32(static_cast<std::uint32_t>(value.size()));
        for (unsigned char c : value)
            u8(c);
    }
    void payload(std::span<const std::byte> value)
    {
        if (value.size() > 65536U)
            throw std::length_error("Regional event payload exceeds 64 KiB");
        u32(static_cast<std::uint32_t>(value.size()));
        bytes_.insert(bytes_.end(), value.begin(), value.end());
    }
    std::vector<std::byte> take()
    {
        return std::move(bytes_);
    }

  private:
    std::vector<std::byte> bytes_;
};
class RegionalEventReader final
{
  public:
    explicit RegionalEventReader(std::span<const std::byte> bytes) : bytes_{bytes} {}
    std::uint8_t u8()
    {
        require(1);
        return std::to_integer<std::uint8_t>(bytes_[position_++]);
    }
    std::uint32_t u32()
    {
        std::uint32_t v = 0;
        for (unsigned i = 0; i < 4; ++i)
            v |= static_cast<std::uint32_t>(u8()) << (i * 8U);
        return v;
    }
    std::uint64_t u64()
    {
        std::uint64_t v = 0;
        for (unsigned i = 0; i < 8; ++i)
            v |= static_cast<std::uint64_t>(u8()) << (i * 8U);
        return v;
    }
    std::string string()
    {
        const auto n = u32();
        if (n > 4096U)
            throw std::invalid_argument("Regional event string length exceeds limit");
        require(n);
        std::string v;
        v.reserve(n);
        for (std::uint32_t i = 0; i < n; ++i)
            v.push_back(static_cast<char>(u8()));
        return v;
    }
    std::vector<std::byte> payload()
    {
        const auto n = u32();
        if (n > 65536U)
            throw std::invalid_argument("Regional event payload length exceeds limit");
        require(n);
        std::vector<std::byte> v(bytes_.begin() + static_cast<std::ptrdiff_t>(position_),
                                 bytes_.begin() + static_cast<std::ptrdiff_t>(position_ + n));
        position_ += n;
        return v;
    }
    bool finished() const noexcept
    {
        return position_ == bytes_.size();
    }

  private:
    void require(std::size_t n) const
    {
        if (n > bytes_.size() - position_)
            throw std::invalid_argument("Truncated regional event ledger snapshot");
    }
    std::span<const std::byte> bytes_;
    std::size_t position_{0};
};
} // namespace detail

class PreparedRegionalEventLedgerCommit;

/// Durable Important/Critical event metadata and idempotent delivery receipts.
/// Capacity bounds retained event records; no event or receipt is silently evicted.
class RegionalEventLedger final
{
  public:
    static constexpr std::uint32_t schema_version = 2;
    static constexpr std::size_t maximum_event_records = 65536U;
    static constexpr std::size_t maximum_payload_bytes = 16U * 1024U * 1024U;

    explicit RegionalEventLedger(world::WorldId world, std::size_t capacity = 4096U)
        : world_{world}, capacity_{capacity}
    {
        if (!world_ || capacity_ == 0 || capacity_ > maximum_event_records)
            throw std::invalid_argument(
                "Regional event ledger requires a world and bounded capacity");
    }

    [[nodiscard]] world::WorldId world_id() const noexcept
    {
        return world_;
    }
    [[nodiscard]] std::size_t capacity() const noexcept
    {
        return capacity_;
    }
    [[nodiscard]] const std::map<EventId, RegionalEventMetadata> &events() const noexcept
    {
        return events_;
    }
    [[nodiscard]] const std::map<EventId, RegionalEventReceipt> &receipts() const noexcept
    {
        return receipts_;
    }

    [[nodiscard]] core::Result<EventId>
    schedule_tracked_event(SimulationScheduler &scheduler, core::time::WorldTick scheduled_tick,
                           std::int32_t priority, std::string event_type, EventPayload payload,
                           core::time::WorldTick current_tick, world::WorldId world,
                           world::LocalAreaId local_area, std::string producer_system_id,
                           std::string consumer_system_id, RegionalEventImportance importance,
                           bool has_calendar_day = false, std::uint64_t calendar_day = 0)
    {
        auto checkpoint = scheduler;
        try
        {
            const auto id = scheduler.schedule(scheduled_tick, priority, std::move(event_type),
                                               std::move(payload), current_tick);
            const auto snapshot = scheduler.snapshot();
            const auto event =
                std::find_if(snapshot.pending_events.begin(), snapshot.pending_events.end(),
                             [id](const EventRecord &record) { return record.id == id; });
            if (event == snapshot.pending_events.end())
            {
                scheduler.swap(checkpoint);
                return core::Result<EventId>::failure(
                    {core::ErrorCode::invalid_state,
                     "Scheduled Important/Critical event was not retained by the scheduler"});
            }
            const auto metadata = enqueue_scheduled(
                *event, world, local_area, std::move(producer_system_id),
                std::move(consumer_system_id), importance, has_calendar_day, calendar_day);
            if (!metadata)
            {
                scheduler.swap(checkpoint);
                return core::Result<EventId>::failure(metadata.error());
            }
            return core::Result<EventId>::success(id);
        }
        catch (const std::exception &error)
        {
            scheduler.swap(checkpoint);
            return core::Result<EventId>::failure({core::ErrorCode::invalid_state, error.what()});
        }
    }

    [[nodiscard]] core::Result<void>
    enqueue_scheduled(const EventRecord &scheduled, world::WorldId world,
                      world::LocalAreaId local_area, std::string producer_system_id,
                      std::string consumer_system_id, RegionalEventImportance importance,
                      bool has_calendar_day = false, std::uint64_t calendar_day = 0)
    {
        RegionalEventMetadata metadata;
        metadata.id = scheduled.id;
        metadata.world = world;
        metadata.local_area = local_area;
        metadata.world_tick = scheduled.order.scheduled_tick;
        metadata.scheduler_priority = scheduled.order.priority;
        metadata.calendar_day = calendar_day;
        metadata.has_calendar_day = has_calendar_day;
        metadata.event_type = scheduled.event_type;
        metadata.producer_system_id = std::move(producer_system_id);
        metadata.consumer_system_id = std::move(consumer_system_id);
        metadata.schema_version = scheduled.payload.schema_version;
        metadata.importance = importance;
        metadata.deterministic_sequence = scheduled.order.stable_sequence;
        metadata.payload = scheduled.payload.bytes;
        return enqueue(std::move(metadata));
    }

    [[nodiscard]] PreparedTickCommitResult
    prepare_receipt_commit(std::vector<RegionalEventReceipt> receipts);
    [[nodiscard]] PreparedTickCommitResult
    prepare_dispatched_event_receipts(std::span<const EventRecord> dispatched_events,
                                      std::uint64_t delivered_world_tick,
                                      std::uint64_t result_hash = 0);

    [[nodiscard]] core::Result<void> enqueue(RegionalEventMetadata event)
    {
        if (!event.id || event.world != world_ || !event.local_area || event.schema_version == 0 ||
            !detail::is_stable_event_identifier(event.event_type) ||
            !detail::is_stable_event_identifier(event.producer_system_id) ||
            !detail::is_stable_event_identifier(event.consumer_system_id) ||
            event.event_type.size() > 256U || event.producer_system_id.size() > 128U ||
            event.consumer_system_id.size() > 128U || event.payload.size() > 65536U ||
            payload_bytes_ > maximum_payload_bytes - event.payload.size() ||
            (event.importance != RegionalEventImportance::important &&
             event.importance != RegionalEventImportance::critical))
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument,
                 "Invalid regional Important/Critical event metadata"});
        if (events_.size() >= capacity_)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Regional event ledger is full; event was not dropped"});
        if (events_.contains(event.id))
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument, "Duplicate regional EventId"});
        const auto sequence = sequences_.insert(event.deterministic_sequence);
        if (!sequence.second)
            return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                                                "Duplicate regional deterministic event sequence"});
        const auto payload_size = event.payload.size();
        try
        {
            const auto inserted = events_.emplace(event.id, std::move(event));
            if (!inserted.second)
            {
                sequences_.erase(sequence.first);
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_argument, "Duplicate regional EventId"});
            }
            payload_bytes_ += payload_size;
        }
        catch (...)
        {
            sequences_.erase(sequence.first);
            throw;
        }
        return core::Result<void>::success();
    }

    [[nodiscard]] std::vector<RegionalEventMetadata> pending_events() const
    {
        std::vector<RegionalEventMetadata> result;
        for (const auto &[id, event] : events_)
        {
            static_cast<void>(id);
            if (!has_receipt(event.id, event.consumer_system_id))
                result.push_back(event);
        }
        std::sort(result.begin(), result.end(),
                  [](const auto &a, const auto &b)
                  {
                      return std::tie(a.world_tick, a.scheduler_priority, a.deterministic_sequence,
                                      a.id.value) < std::tie(b.world_tick, b.scheduler_priority,
                                                             b.deterministic_sequence, b.id.value);
                  });
        return result;
    }

    [[nodiscard]] bool is_critical_event(EventId id) const noexcept
    {
        const auto event = events_.find(id);
        return event != events_.end() &&
               event->second.importance == RegionalEventImportance::critical &&
               !has_receipt(id, event->second.consumer_system_id);
    }

    [[nodiscard]] bool has_receipt(EventId id, std::string_view consumer) const noexcept
    {
        const auto receipt = receipts_.find(id);
        return receipt != receipts_.end() && receipt->second.consumer_system_id == consumer;
    }

    [[nodiscard]] core::Result<void> record_receipt(RegionalEventReceipt receipt)
    {
        if (!receipt.event_id || !detail::is_stable_event_identifier(receipt.consumer_system_id))
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument, "Invalid regional event receipt"});
        const auto event = events_.find(receipt.event_id);
        if (event == events_.end() ||
            event->second.consumer_system_id != receipt.consumer_system_id ||
            receipt.delivered_world_tick < event->second.world_tick)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state, "Receipt does not match a pending event"});
        const auto previous = receipts_.find(receipt.event_id);
        if (previous != receipts_.end())
        {
            return previous->second == receipt
                       ? core::Result<void>::success()
                       : core::Result<void>::failure(
                             {core::ErrorCode::invalid_state,
                              "Conflicting receipt for an already delivered event"});
        }
        receipts_.emplace(receipt.event_id, std::move(receipt));
        return core::Result<void>::success();
    }

    void swap(RegionalEventLedger &other) noexcept
    {
        std::swap(world_, other.world_);
        std::swap(capacity_, other.capacity_);
        events_.swap(other.events_);
        sequences_.swap(other.sequences_);
        receipts_.swap(other.receipts_);
        std::swap(payload_bytes_, other.payload_bytes_);
    }

    [[nodiscard]] std::uint64_t canonical_hash() const noexcept
    {
        std::uint64_t hash = 14695981039346656037ULL;
        const auto byte = [&](std::uint8_t v)
        {
            hash ^= v;
            hash *= 1099511628211ULL;
        };
        const auto integer = [&](std::uint64_t v, unsigned width)
        {
            for (unsigned i = 0; i < width; ++i)
                byte(static_cast<std::uint8_t>(v >> (i * 8U)));
        };
        const auto string = [&](std::string_view v)
        {
            integer(v.size(), 4);
            for (unsigned char c : v)
                byte(c);
        };
        integer(schema_version, 4);
        integer(world_.value, 8);
        integer(capacity_, 8);
        integer(events_.size(), 8);
        for (const auto &[id, e] : events_)
        {
            static_cast<void>(id);
            integer(e.id.value, 8);
            integer(e.world.value, 8);
            integer(e.local_area.value, 8);
            integer(e.world_tick, 8);
            integer(static_cast<std::uint32_t>(e.scheduler_priority), 4);
            integer(e.calendar_day, 8);
            byte(e.has_calendar_day ? 1 : 0);
            string(e.event_type);
            string(e.producer_system_id);
            string(e.consumer_system_id);
            integer(e.schema_version, 4);
            byte(static_cast<std::uint8_t>(e.importance));
            integer(e.deterministic_sequence, 8);
            integer(e.payload.size(), 4);
            for (auto v : e.payload)
                byte(std::to_integer<std::uint8_t>(v));
        }
        integer(receipts_.size(), 8);
        for (const auto &[id, receipt] : receipts_)
        {
            static_cast<void>(id);
            integer(receipt.event_id.value, 8);
            string(receipt.consumer_system_id);
            integer(receipt.delivered_world_tick, 8);
            integer(receipt.result_hash, 8);
        }
        return hash;
    }

    [[nodiscard]] std::vector<std::byte> serialize() const
    {
        detail::RegionalEventWriter w;
        for (const char c : std::string_view{"E9EV"})
            w.u8(static_cast<std::uint8_t>(c));
        w.u32(schema_version);
        w.u64(world_.value);
        w.u64(capacity_);
        w.u64(events_.size());
        for (const auto &[id, e] : events_)
        {
            static_cast<void>(id);
            w.u64(e.id.value);
            w.u64(e.world.value);
            w.u64(e.local_area.value);
            w.u64(e.world_tick);
            w.u32(static_cast<std::uint32_t>(e.scheduler_priority));
            w.u64(e.calendar_day);
            w.u8(e.has_calendar_day ? 1 : 0);
            w.string(e.event_type);
            w.string(e.producer_system_id);
            w.string(e.consumer_system_id);
            w.u32(e.schema_version);
            w.u8(static_cast<std::uint8_t>(e.importance));
            w.u64(e.deterministic_sequence);
            w.payload(e.payload);
        }
        w.u64(receipts_.size());
        for (const auto &[id, receipt] : receipts_)
        {
            static_cast<void>(id);
            w.u64(receipt.event_id.value);
            w.string(receipt.consumer_system_id);
            w.u64(receipt.delivered_world_tick);
            w.u64(receipt.result_hash);
        }
        return w.take();
    }

    [[nodiscard]] static RegionalEventLedger deserialize(std::span<const std::byte> bytes)
    {
        detail::RegionalEventReader r{bytes};
        for (const char expected : std::string_view{"E9EV"})
            if (r.u8() != static_cast<std::uint8_t>(expected))
                throw std::invalid_argument("Invalid regional event ledger magic");
        if (r.u32() != schema_version)
            throw std::invalid_argument("Unsupported regional event ledger schema");
        const world::WorldId world_id{r.u64()};
        const auto capacity = r.u64(), count = r.u64();
        if (!capacity || capacity > maximum_event_records || count > capacity)
            throw std::invalid_argument("Invalid regional event ledger capacity/count");
        RegionalEventLedger ledger{world_id, static_cast<std::size_t>(capacity)};
        for (std::uint64_t i = 0; i < count; ++i)
        {
            RegionalEventMetadata e;
            e.id = EventId{r.u64()};
            e.world = world::WorldId{r.u64()};
            e.local_area = world::LocalAreaId{r.u64()};
            e.world_tick = r.u64();
            e.scheduler_priority = static_cast<std::int32_t>(r.u32());
            e.calendar_day = r.u64();
            e.has_calendar_day = r.u8() != 0;
            e.event_type = r.string();
            e.producer_system_id = r.string();
            e.consumer_system_id = r.string();
            e.schema_version = r.u32();
            e.importance = static_cast<RegionalEventImportance>(r.u8());
            e.deterministic_sequence = r.u64();
            e.payload = r.payload();
            auto result = ledger.enqueue(std::move(e));
            if (!result)
                throw std::invalid_argument(result.error().message);
        }
        const auto receipt_count = r.u64();
        if (receipt_count > count)
            throw std::invalid_argument("Regional event receipt count exceeds event count");
        for (std::uint64_t i = 0; i < receipt_count; ++i)
        {
            RegionalEventReceipt receipt{EventId{r.u64()}, r.string(), r.u64(), r.u64()};
            auto result = ledger.record_receipt(std::move(receipt));
            if (!result)
                throw std::invalid_argument(result.error().message);
        }
        if (!r.finished())
            throw std::invalid_argument("Trailing regional event ledger snapshot bytes");
        return ledger;
    }

  private:
    world::WorldId world_{};
    std::size_t capacity_{0};
    std::map<EventId, RegionalEventMetadata> events_;
    std::set<std::uint64_t> sequences_;
    std::map<EventId, RegionalEventReceipt> receipts_;
    std::size_t payload_bytes_{0};
};

class NoopPreparedRegionalEventCommit final : public PreparedTickCommit
{
  public:
    void publish() noexcept override {}
};

class PreparedRegionalEventLedgerCommit final : public PreparedTickCommit
{
  public:
    PreparedRegionalEventLedgerCommit(RegionalEventLedger &target, RegionalEventLedger candidate)
        : target_{target}, candidate_{std::move(candidate)}
    {
    }

    void publish() noexcept override
    {
        target_.swap(candidate_);
    }

  private:
    RegionalEventLedger &target_;
    RegionalEventLedger candidate_;
};

inline PreparedTickCommitResult
RegionalEventLedger::prepare_receipt_commit(std::vector<RegionalEventReceipt> receipts)
{
    if (receipts.empty())
    {
        return PreparedTickCommitResult::failure("Receipt transaction cannot be empty");
    }
    auto candidate = *this;
    for (auto &receipt : receipts)
    {
        const auto result = candidate.record_receipt(std::move(receipt));
        if (!result)
        {
            return PreparedTickCommitResult::failure(result.error().message);
        }
    }
    return PreparedTickCommitResult::success(
        std::make_unique<PreparedRegionalEventLedgerCommit>(*this, std::move(candidate)));
}

inline PreparedTickCommitResult RegionalEventLedger::prepare_dispatched_event_receipts(
    std::span<const EventRecord> dispatched_events, std::uint64_t delivered_world_tick,
    std::uint64_t result_hash)
{
    const auto has_tracked_event =
        std::any_of(dispatched_events.begin(), dispatched_events.end(),
                    [this](const EventRecord &event) { return events_.contains(event.id); });
    if (!has_tracked_event)
    {
        return PreparedTickCommitResult::success(
            std::make_unique<NoopPreparedRegionalEventCommit>());
    }

    auto candidate = *this;
    for (const auto &dispatched : dispatched_events)
    {
        const auto found = candidate.events_.find(dispatched.id);
        if (found == candidate.events_.end())
        {
            continue; // Routine events have no Important/Critical metadata record.
        }
        const auto &metadata = found->second;
        if (metadata.world_tick != dispatched.order.scheduled_tick ||
            metadata.scheduler_priority != dispatched.order.priority ||
            metadata.deterministic_sequence != dispatched.order.stable_sequence ||
            metadata.event_type != dispatched.event_type ||
            metadata.schema_version != dispatched.payload.schema_version ||
            metadata.payload != dispatched.payload.bytes)
        {
            return PreparedTickCommitResult::failure(
                "Dispatched event does not match its durable Important/Critical metadata");
        }
        const auto receipt = candidate.record_receipt(
            {dispatched.id, metadata.consumer_system_id, delivered_world_tick, result_hash});
        if (!receipt)
        {
            return PreparedTickCommitResult::failure(receipt.error().message);
        }
    }
    return PreparedTickCommitResult::success(
        std::make_unique<PreparedRegionalEventLedgerCommit>(*this, std::move(candidate)));
}

class RegionalEventLedgerParticipant final : public persistence::SnapshotParticipant
{
  public:
    static constexpr std::string_view id{"eldoria.gy09.events"};
    explicit RegionalEventLedgerParticipant(std::shared_ptr<RegionalEventLedger> ledger)
        : ledger_{std::move(ledger)}
    {
        if (!ledger_)
            throw std::invalid_argument("Regional event ledger participant requires a ledger");
    }
    [[nodiscard]] std::string_view participant_id() const noexcept override
    {
        return id;
    }
    [[nodiscard]] std::uint32_t schema_version() const noexcept override
    {
        return RegionalEventLedger::schema_version;
    }
    [[nodiscard]] std::vector<std::byte> capture_state() const override
    {
        return ledger_->serialize();
    }
    [[nodiscard]] const std::shared_ptr<RegionalEventLedger> &ledger() const noexcept
    {
        return ledger_;
    }

  private:
    std::shared_ptr<RegionalEventLedger> ledger_;
};

inline void
register_regional_event_ledger_factory(persistence::SnapshotParticipantRegistry &registry)
{
    registry.register_factory(
        std::string{RegionalEventLedgerParticipant::id},
        [](std::uint32_t schema,
           std::span<const std::byte> payload) -> std::unique_ptr<persistence::SnapshotParticipant>
        {
            if (schema != RegionalEventLedger::schema_version)
                throw std::invalid_argument("Unsupported regional event participant schema");
            auto ledger =
                std::make_shared<RegionalEventLedger>(RegionalEventLedger::deserialize(payload));
            return std::make_unique<RegionalEventLedgerParticipant>(std::move(ledger));
        });
}

} // namespace eldoria::simulation
