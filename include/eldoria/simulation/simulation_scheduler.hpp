#pragma once
#include "eldoria/core/time/world_tick.hpp"
#include "eldoria/simulation/deterministic_event_order.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace eldoria::simulation {
struct EventId final {
    std::uint64_t value{0};
    [[nodiscard]] friend constexpr auto operator<=>(EventId, EventId) noexcept = default;
};
struct EventPayload final {
    std::uint32_t schema_version{1};
    std::vector<std::byte> bytes;
};
struct EventRecord final {
    EventId id{};
    EventOrderKey order{};
    std::string event_type;
    EventPayload payload;
};
struct SimulationSchedulerSnapshot final {
    std::vector<EventRecord> pending_events;
    std::uint64_t next_event_id{1};
    bool event_ids_exhausted{false};
    std::uint64_t next_sequence{0};
    bool sequences_exhausted{false};
    bool has_committed_tick{false};
    core::time::WorldTick last_committed_tick{0};
};
enum class ScheduledEventState : std::uint8_t { pending, claimed, completed };
enum class EventSchedulingPhase : std::uint8_t {
    outside_tick, input_command_boundary, due_events, world_state_transitions,
    actors_and_continuous_simulation, actions_and_activities,
    post_simulation_events, validation_and_commit
};

/// Deterministic, single-threaded scheduler. A value copy is a complete
/// in-memory checkpoint for a caller-owned tick transaction.
class SimulationScheduler final {
public:
    explicit SimulationScheduler(std::uint64_t first_event_id = 1,
        std::uint64_t first_sequence = 0) noexcept
        : next_event_id_{first_event_id}, sequence_{first_sequence} {}

    [[nodiscard]] EventId schedule(core::time::WorldTick scheduled_tick,
        std::int32_t priority, std::string event_type, EventPayload payload,
        core::time::WorldTick current_tick) {
        if (scheduled_tick < current_tick
            || (phase_ != EventSchedulingPhase::outside_tick
                && scheduled_tick < active_tick_)
            || (phase_ == EventSchedulingPhase::outside_tick
                && has_committed_tick_ && scheduled_tick <= last_committed_tick_))
            throw std::invalid_argument{"Cannot schedule an event in the past"};
        if (event_type.empty())
            throw std::invalid_argument{"Event type cannot be empty"};
        for (const unsigned char c : event_type) {
            const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
            if (!valid)
                throw std::invalid_argument{"Event type must be a stable ASCII identifier"};
        }
        if (scheduled_tick == active_tick_
            && (phase_ == EventSchedulingPhase::post_simulation_events
                || phase_ == EventSchedulingPhase::validation_and_commit))
            throw std::logic_error{"Same-tick scheduling is closed after the post-event boundary"};
        if (payload.schema_version == 0)
            throw std::invalid_argument{"Event payload schema version must be non-zero"};
        if (event_ids_exhausted_ || sequence_.exhausted())
            throw std::overflow_error{"Event identity or stable sequence space exhausted"};

        const auto id_value = next_event_id_;
        const auto sequence_value = sequence_.next();
        if (!sequence_value)
            throw std::overflow_error{"Stable event sequence space exhausted"};
        if (next_event_id_ == std::numeric_limits<std::uint64_t>::max())
            event_ids_exhausted_ = true;
        else
            ++next_event_id_;

        const bool due_phase_has_passed =
            phase_ >= EventSchedulingPhase::due_events
            && phase_ < EventSchedulingPhase::post_simulation_events;
        const auto eligible_phase =
            scheduled_tick == active_tick_ && due_phase_has_passed
                ? EventSchedulingPhase::post_simulation_events
                : EventSchedulingPhase::due_events;
        EventRecord record{EventId{id_value},
            EventOrderKey{scheduled_tick, priority, *sequence_value},
            std::move(event_type), std::move(payload)};
        const auto id = record.id;
        entries_.emplace(id, Entry{std::move(record), ScheduledEventState::pending,
            eligible_phase});
        return id;
    }

    void begin_tick(core::time::WorldTick target_tick) {
        if (phase_ != EventSchedulingPhase::outside_tick)
            throw std::logic_error{"A scheduler tick is already active"};
        if (has_committed_tick_ && target_tick <= last_committed_tick_)
            throw std::invalid_argument{"Scheduler tick must advance beyond the last committed tick"};
        active_tick_ = target_tick;
        phase_ = EventSchedulingPhase::input_command_boundary;
        claimed_this_tick_.clear();
        for (auto& [id, entry] : entries_) {
            static_cast<void>(id);
            if (entry.state == ScheduledEventState::pending
                && entry.record.order.scheduled_tick <= active_tick_)
                entry.eligible_phase = EventSchedulingPhase::due_events;
        }
    }

    void enter_phase(EventSchedulingPhase phase) {
        if (phase_ == EventSchedulingPhase::outside_tick
            || phase == EventSchedulingPhase::outside_tick
            || static_cast<std::uint8_t>(phase) < static_cast<std::uint8_t>(phase_))
            throw std::logic_error{"Invalid or backwards scheduler phase transition"};
        phase_ = phase;
    }

    [[nodiscard]] std::vector<EventRecord> take_due_events() {
        if (phase_ != EventSchedulingPhase::due_events
            && phase_ != EventSchedulingPhase::post_simulation_events)
            throw std::logic_error{"Due events can only be claimed in an event phase"};
        std::vector<Entry*> due;
        for (auto& [id, entry] : entries_) {
            static_cast<void>(id);
            if (entry.state == ScheduledEventState::pending
                && entry.record.order.scheduled_tick <= active_tick_
                && entry.eligible_phase == phase_)
                due.push_back(&entry);
        }
        std::sort(due.begin(), due.end(), [](const Entry* lhs, const Entry* rhs) {
            return lhs->record.order < rhs->record.order;
        });
        std::vector<EventRecord> result;
        result.reserve(due.size());
        for (auto* entry : due) {
            entry->state = ScheduledEventState::claimed;
            claimed_this_tick_.push_back(entry->record.id);
            result.push_back(entry->record);
        }
        return result;
    }

    [[nodiscard]] bool cancel(EventId id) noexcept {
        const auto found = entries_.find(id);
        if (found == entries_.end() || found->second.state != ScheduledEventState::pending)
            return false;
        entries_.erase(found);
        return true;
    }
    [[nodiscard]] bool contains(EventId id) const noexcept { return entries_.contains(id); }
    [[nodiscard]] std::optional<core::time::WorldTick> next_scheduled_tick() const noexcept {
        std::optional<core::time::WorldTick> next;
        for (const auto& [id, entry] : entries_) {
            static_cast<void>(id);
            if (entry.state != ScheduledEventState::pending) continue;
            const auto tick = entry.record.order.scheduled_tick;
            if (!next || tick < *next) next = tick;
        }
        return next;
    }

    /// Returns a value snapshot of pending records in canonical event order.
    [[nodiscard]] std::vector<EventRecord> pending_events() const {
        std::vector<EventRecord> result;
        for (const auto& [id, entry] : entries_) {
            static_cast<void>(id);
            if (entry.state == ScheduledEventState::pending)
                result.push_back(entry.record);
        }
        std::sort(result.begin(), result.end(),
            [](const EventRecord& lhs, const EventRecord& rhs) {
                return lhs.order < rhs.order;
            });
        return result;
    }
    [[nodiscard]] SimulationSchedulerSnapshot snapshot() const {
        if (phase_ != EventSchedulingPhase::outside_tick || !claimed_this_tick_.empty())
            throw std::logic_error{"Scheduler snapshot requires an outside-tick commit boundary"};
        return {pending_events(), next_event_id_, event_ids_exhausted_, sequence_.next_value(),
            sequence_.exhausted(), has_committed_tick_, last_committed_tick_};
    }

    void restore_snapshot(const SimulationSchedulerSnapshot& state) {
        if (phase_ != EventSchedulingPhase::outside_tick || !entries_.empty()
            || !claimed_this_tick_.empty())
            throw std::logic_error{"Scheduler restore requires an empty staging scheduler"};
        if ((!state.event_ids_exhausted && state.next_event_id == 0)
            || (state.has_committed_tick && state.last_committed_tick == 0 && !state.pending_events.empty()))
            throw std::invalid_argument{"Invalid scheduler continuation counters"};
        std::set<std::uint64_t> ids;
        std::set<std::uint64_t> sequences;
        std::uint64_t max_id = 0, max_sequence = 0;
        bool has_pending_sequence = false;
        for (const auto& event : state.pending_events) {
            if (event.id.value == 0 || event.payload.schema_version == 0 || event.event_type.empty()
                || !ids.insert(event.id.value).second
                || !sequences.insert(event.order.stable_sequence).second
                || (state.has_committed_tick && event.order.scheduled_tick <= state.last_committed_tick))
                throw std::invalid_argument{"Invalid pending event in scheduler snapshot"};
            for (const unsigned char c : event.event_type) {
                const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                    || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
                if (!valid) throw std::invalid_argument{"Invalid event type in scheduler snapshot"};
            }
            max_id = std::max(max_id, event.id.value);
            max_sequence = std::max(max_sequence, event.order.stable_sequence);
            has_pending_sequence = true;
        }
        if ((!state.event_ids_exhausted && state.next_event_id <= max_id)
            || (!state.sequences_exhausted && has_pending_sequence
                && state.next_sequence <= max_sequence))
            throw std::invalid_argument{"Scheduler counters would reuse an issued identity"};
        for (const auto& event : state.pending_events)
            entries_.emplace(event.id, Entry{event, ScheduledEventState::pending,
                EventSchedulingPhase::due_events});
        next_event_id_ = state.next_event_id;
        event_ids_exhausted_ = state.event_ids_exhausted;
        sequence_ = StableSequenceGenerator{state.next_sequence, state.sequences_exhausted};
        has_committed_tick_ = state.has_committed_tick;
        last_committed_tick_ = state.last_committed_tick;
        active_tick_ = 0;
        phase_ = EventSchedulingPhase::outside_tick;
    }

    [[nodiscard]] ScheduledEventState state(EventId id) const {
        const auto found = entries_.find(id);
        if (found == entries_.end()) throw std::out_of_range{"Unknown event ID"};
        return found->second.state;
    }
    void complete(EventId id) { require_claimed(id).state = ScheduledEventState::completed; }
    void fail(EventId id) { require_claimed(id).state = ScheduledEventState::pending; }
    void release_claims() noexcept {
        for (const auto id : claimed_this_tick_) {
            const auto found = entries_.find(id);
            if (found != entries_.end() && found->second.state == ScheduledEventState::claimed)
                found->second.state = ScheduledEventState::pending;
        }
        claimed_this_tick_.clear();
    }
    void finish_tick() {
        if (phase_ != EventSchedulingPhase::validation_and_commit)
            throw std::logic_error{"Scheduler tick can finish only at validation/commit"};
        for (const auto& [id, entry] : entries_) {
            static_cast<void>(id);
            if (entry.record.order.scheduled_tick <= active_tick_
                && entry.state != ScheduledEventState::completed)
                throw std::logic_error{"Cannot commit a tick with due events not completed"};
        }
        last_committed_tick_ = active_tick_;
        has_committed_tick_ = true;
        phase_ = EventSchedulingPhase::outside_tick;
        claimed_this_tick_.clear();
    }
    void swap(SimulationScheduler& other) noexcept {
        entries_.swap(other.entries_);
        claimed_this_tick_.swap(other.claimed_this_tick_);
        std::swap(next_event_id_, other.next_event_id_);
        std::swap(event_ids_exhausted_, other.event_ids_exhausted_);
        std::swap(sequence_, other.sequence_);
        std::swap(active_tick_, other.active_tick_);
        std::swap(last_committed_tick_, other.last_committed_tick_);
        std::swap(has_committed_tick_, other.has_committed_tick_);
        std::swap(phase_, other.phase_);
    }
    friend void swap(SimulationScheduler& lhs, SimulationScheduler& rhs) noexcept {
        lhs.swap(rhs);
    }

    [[nodiscard]] core::time::WorldTick active_tick() const noexcept { return active_tick_; }
    [[nodiscard]] EventSchedulingPhase phase() const noexcept { return phase_; }
    [[nodiscard]] core::time::WorldTick last_committed_tick() const noexcept {
        return last_committed_tick_;
    }

private:
    struct Entry final {
        EventRecord record;
        ScheduledEventState state{ScheduledEventState::pending};
        EventSchedulingPhase eligible_phase{EventSchedulingPhase::due_events};
    };
    [[nodiscard]] Entry& require_claimed(EventId id) {
        const auto found = entries_.find(id);
        if (found == entries_.end() || found->second.state != ScheduledEventState::claimed)
            throw std::logic_error{"Only a claimed event can transition"};
        return found->second;
    }
    std::map<EventId, Entry> entries_;
    std::vector<EventId> claimed_this_tick_;
    std::uint64_t next_event_id_{1};
    bool event_ids_exhausted_{false};
    StableSequenceGenerator sequence_{};
    core::time::WorldTick active_tick_{0};
    core::time::WorldTick last_committed_tick_{0};
    bool has_committed_tick_{false};
    EventSchedulingPhase phase_{EventSchedulingPhase::outside_tick};
};

using ScheduledEventHandler =
    std::function<PipelineOperationResult(const TickContext&, const EventRecord&)>;

/// Stable event-type registry; invocation follows the already ordered event vector.
class EventHandlerRegistry final {
public:
    void register_handler(std::string event_type, ScheduledEventHandler handler)
    {
        register_handler(std::move(event_type), 1, std::move(handler));
    }

    void register_handler(std::string event_type, std::uint32_t payload_schema_version,
        ScheduledEventHandler handler)
    {
        if (event_type.empty() || !handler || payload_schema_version == 0)
            throw std::invalid_argument{"Event handler requires a type, schema version and callback"};
        for (const unsigned char c : event_type)
        {
            const bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
            if (!valid)
                throw std::invalid_argument{"Event handler type must be a stable ASCII identifier"};
        }
        if (!handlers_.emplace(std::move(event_type),
            HandlerEntry{payload_schema_version, std::move(handler)}).second)
            throw std::logic_error{"Duplicate event handler registration"};
    }

    [[nodiscard]] bool has_handler(std::string_view event_type) const noexcept
    {
        return handlers_.find(event_type) != handlers_.end();
    }

    [[nodiscard]] bool supports_schema(std::string_view event_type,
        std::uint32_t payload_schema_version) const noexcept
    {
        const auto found = handlers_.find(event_type);
        return found != handlers_.end()
            && found->second.payload_schema_version == payload_schema_version;
    }

    using BeforeHandlerCallback =
        std::function<void(const TickContext&, const EventRecord&)>;

    [[nodiscard]] PipelineOperationResult dispatch(
        const TickContext& context,
        const std::vector<EventRecord>& events,
        const BeforeHandlerCallback& before_handler = {}) const
    {
        for (const auto& event : events)
        {
            const auto found = handlers_.find(event.event_type);
            if (found == handlers_.end())
            {
                return PipelineOperationResult::failure(
                    "No handler registered for event type: " + event.event_type);
            }
            if (found->second.payload_schema_version != event.payload.schema_version)
            {
                return PipelineOperationResult::failure(
                    "Unsupported payload schema for event type: " + event.event_type);
            }

            if (before_handler)
            {
                before_handler(context, event);
            }

            auto result = found->second.callback(context, event);
            if (!result.succeeded)
            {
                return result;
            }
        }
        return PipelineOperationResult::success();
    }
private:
    struct HandlerEntry final
    {
        std::uint32_t payload_schema_version{1};
        ScheduledEventHandler callback;
    };
    std::map<std::string, HandlerEntry, std::less<>> handlers_;
};
} // namespace eldoria::simulation
