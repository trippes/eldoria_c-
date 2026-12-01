#pragma once

#include "eldoria/core/time/world_tick.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/world_instance.hpp"

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace eldoria::simulation
{

class ActionSystemPipeline;

struct ActorId final
{
    std::uint64_t value{0};
    [[nodiscard]] explicit constexpr operator bool() const noexcept { return value != 0; }
    [[nodiscard]] friend constexpr auto operator<=>(const ActorId&, const ActorId&) noexcept = default;
};

struct ActionId final
{
    std::uint64_t value{0};
    [[nodiscard]] explicit constexpr operator bool() const noexcept { return value != 0; }
    [[nodiscard]] friend constexpr auto operator<=>(const ActionId&, const ActionId&) noexcept = default;
};

enum class ActionLifecycle : std::uint8_t
{
    accepted,
    running,
    completed,
    interrupted,
    cancelled,
    failed
};

enum class ActionCriticalInterruptionPolicy : std::uint8_t
{
    continue_action,
    interrupt
};

struct FixedActionDuration final
{
    core::time::WorldTick ticks{0};
};

struct ActionProgressContext final
{
    ActorId actor;
    ActionId action;
    core::time::WorldTick from_tick{0};
    core::time::WorldTick to_tick{0};
    std::uint64_t current_progress{0};
    std::uint32_t payload_schema_version{1};
    std::span<const std::byte> payload_bytes;
};

struct ActionProgressResult final
{
    bool succeeded{true};
    bool completed{false};
    std::uint64_t progress{0};
    std::string message;

    [[nodiscard]] static ActionProgressResult success(
        std::uint64_t progress, bool completed = false)
    {
        return {true, completed, progress, {}};
    }
    [[nodiscard]] static ActionProgressResult failure(std::string message)
    {
        return {false, false, 0, std::move(message)};
    }
};

using ActionProgressFunction =
    std::function<ActionProgressResult(const ActionProgressContext&)>;

struct VariableActionDuration final
{
    ActionProgressFunction advance;
};

using ActionDuration =
    std::variant<FixedActionDuration, VariableActionDuration>;

namespace detail
{
[[nodiscard]] inline bool valid_action_identifier(const std::string& value) noexcept
{
    if (value.empty()) return false;
    for (const unsigned char c : value)
    {
        const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = c >= '0' && c <= '9';
        if (!alpha && !digit && c != '.' && c != '_' && c != '-') return false;
    }
    return true;
}
} // namespace detail

/// Immutable action metadata. Instances retain shared ownership of this definition.
class ActionDefinition final
{
public:
    ActionDefinition(
        std::string id,
        std::uint32_t payload_schema_version,
        ActionDuration duration,
        std::vector<std::string> channels = {},
        ActionCriticalInterruptionPolicy interruption =
            ActionCriticalInterruptionPolicy::continue_action)
        : ActionDefinition{std::move(id), 1, payload_schema_version,
            std::move(duration), std::move(channels), interruption}
    {
    }

    ActionDefinition(
        std::string id,
        std::uint32_t definition_version,
        std::uint32_t payload_schema_version,
        ActionDuration duration,
        std::vector<std::string> channels = {},
        ActionCriticalInterruptionPolicy interruption =
            ActionCriticalInterruptionPolicy::continue_action)
        : id_{std::move(id)}
        , definition_version_{definition_version}
        , payload_schema_version_{payload_schema_version}
        , duration_{std::move(duration)}
        , channels_{std::move(channels)}
        , interruption_{interruption}
    {
        if (!detail::valid_action_identifier(id_))
            throw std::invalid_argument{"Action definition ID must be a stable ASCII identifier"};
        if (definition_version_ == 0)
            throw std::invalid_argument{"Action definition version must be non-zero"};
        if (payload_schema_version_ == 0)
            throw std::invalid_argument{"Action payload schema version must be non-zero"};
        if (const auto* fixed = std::get_if<FixedActionDuration>(&duration_);
            fixed != nullptr && fixed->ticks == 0)
            throw std::invalid_argument{"Fixed action duration must be greater than zero"};
        if (const auto* variable = std::get_if<VariableActionDuration>(&duration_);
            variable != nullptr && !variable->advance)
            throw std::invalid_argument{"Variable action requires a progress function"};
        if (channels_.empty()) channels_.push_back("actor.default");
        std::sort(channels_.begin(), channels_.end());
        if (std::adjacent_find(channels_.begin(), channels_.end()) != channels_.end())
            throw std::invalid_argument{"Action channels must be unique"};
        for (const auto& channel : channels_)
            if (!detail::valid_action_identifier(channel))
                throw std::invalid_argument{"Action channel must be a stable ASCII identifier"};
    }

    ActionDefinition(const ActionDefinition&) = default;
    ActionDefinition(ActionDefinition&&) noexcept = default;
    ActionDefinition& operator=(const ActionDefinition&) = delete;
    ActionDefinition& operator=(ActionDefinition&&) = delete;

    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] std::uint32_t definition_version() const noexcept
    { return definition_version_; }
    [[nodiscard]] std::uint32_t payload_schema_version() const noexcept
    { return payload_schema_version_; }
    [[nodiscard]] const ActionDuration& duration() const noexcept { return duration_; }
    [[nodiscard]] const std::vector<std::string>& channels() const noexcept { return channels_; }
    [[nodiscard]] ActionCriticalInterruptionPolicy interruption_policy() const noexcept
    { return interruption_; }

private:
    std::string id_;
    std::uint32_t definition_version_{1};
    std::uint32_t payload_schema_version_{0};
    ActionDuration duration_;
    std::vector<std::string> channels_;
    ActionCriticalInterruptionPolicy interruption_;
};

struct ActionPayload final
{
    std::uint32_t schema_version{1};
    std::vector<std::byte> bytes;
};

struct ActionRequestResult final
{
    bool accepted{false};
    std::optional<ActionId> action_id;
    std::string reason;
};

struct ActionInstanceView final
{
    ActionId id;
    ActorId actor;
    std::string definition_id;
    std::uint32_t definition_version{1};
    ActionPayload payload;
    ActionLifecycle lifecycle{ActionLifecycle::accepted};
    core::time::WorldTick start_tick{0};
    std::optional<core::time::WorldTick> target_tick;
    core::time::WorldTick last_processed_tick{0};
    std::uint64_t progress{0};
    std::string terminal_reason;
};

struct ActionTerminalEvent final
{
    ActionId action;
    ActorId actor;
    std::string definition_id;
    std::uint32_t definition_version{1};
    ActionLifecycle result{ActionLifecycle::failed};
    core::time::WorldTick terminal_tick{0};
    std::string reason;
    ActionPayload payload;
};

/// One deterministic action registry owned by exactly one WorldInstance.
class ActionSystem final
{
    friend struct ActionSystemTestAccess;
    friend class ActionSystemPersistence;

public:
    explicit ActionSystem(WorldInstance& world) : world_{world}
    {
        if (world_.action_system_created_)
            throw std::logic_error{"A WorldInstance ActionSystem cannot be replaced during the instance lifetime"};
        world_.action_system_created_ = true;
        world_.action_system_ = this;
    }

    ~ActionSystem()
    {
        if (world_.action_system_ == this) world_.action_system_ = nullptr;
    }

    ActionSystem(const ActionSystem&) = delete;
    ActionSystem& operator=(const ActionSystem&) = delete;
    ActionSystem(ActionSystem&&) = delete;
    ActionSystem& operator=(ActionSystem&&) = delete;

    void register_actor(ActorId actor)
    {
        ensure_mutable();
        if (!actor) throw std::invalid_argument{"ActorId zero is invalid"};
        if (!actors_.emplace(actor, true).second)
            throw std::logic_error{"ActorId has already been used in this WorldInstance"};
    }

    void unregister_actor(ActorId actor)
    {
        ensure_mutable();
        const auto found = actors_.find(actor);
        if (found == actors_.end() || !found->second)
            throw std::invalid_argument{"ActorId is not registered in this WorldInstance"};
        // Retain the ID as retired so it cannot be rebound to a different actor.
        found->second = false;
    }

    void set_channel_capacity(ActorId actor, std::string channel, std::uint32_t capacity)
    {
        ensure_mutable();
        require_actor(actor);
        if (!detail::valid_action_identifier(channel) || capacity == 0)
            throw std::invalid_argument{"Channel capacity requires a valid channel and non-zero capacity"};
        std::uint32_t occupied = 0;
        for (const auto& [id, item] : instances_)
        {
            static_cast<void>(id);
            if (item.actor == actor && is_active(item.lifecycle)
                && std::find(item.definition->channels().begin(),
                    item.definition->channels().end(), channel) != item.definition->channels().end())
                ++occupied;
        }
        if (occupied > capacity)
            throw std::logic_error{"New channel capacity is below current occupancy"};
        channel_capacities_[actor][std::move(channel)] = capacity;
    }

    [[nodiscard]] ActionRequestResult request_action(
        ActorId actor, std::shared_ptr<const ActionDefinition> definition,
        ActionPayload payload = {})
    {
        ensure_mutable();
        const auto actor_entry = actors_.find(actor);
        if (!actor || actor_entry == actors_.end() || !actor_entry->second)
            return {false, std::nullopt, "actor_not_registered"};
        if (!definition) return {false, std::nullopt, "missing_action_definition"};
        if (payload.schema_version == 0
            || payload.schema_version != definition->payload_schema_version())
            return {false, std::nullopt, "payload_schema_mismatch"};
        for (const auto& channel : definition->channels())
        {
            std::uint32_t occupied = 0;
            for (const auto& [id, item] : instances_)
            {
                static_cast<void>(id);
                if (item.actor == actor && is_active(item.lifecycle)
                    && std::find(item.definition->channels().begin(),
                        item.definition->channels().end(), channel) != item.definition->channels().end())
                    ++occupied;
            }
            const auto actor_caps = channel_capacities_.find(actor);
            std::uint32_t capacity = 1;
            if (actor_caps != channel_capacities_.end())
            {
                const auto cap = actor_caps->second.find(channel);
                if (cap != actor_caps->second.end()) capacity = cap->second;
            }
            if (occupied >= capacity)
                return {false, std::nullopt, "channel_capacity_exceeded:" + channel};
        }

        const auto start = world_.world_clock().now();
        std::optional<core::time::WorldTick> target;
        if (const auto* fixed = std::get_if<FixedActionDuration>(&definition->duration()))
        {
            core::time::WorldTick computed{0};
            if (!core::time::try_add(start, fixed->ticks, computed))
                return {false, std::nullopt, "target_tick_overflow"};
            target = computed;
        }
        if (action_ids_exhausted_) return {false, std::nullopt, "action_id_exhausted"};
        const ActionId id{next_action_id_};
        if (next_action_id_ == std::numeric_limits<std::uint64_t>::max())
            action_ids_exhausted_ = true;
        else
            ++next_action_id_;
        instances_.emplace(id, Instance{
            id, actor, std::move(definition), std::move(payload),
            ActionLifecycle::accepted, start, target, start, 0, {}
        });
        return {true, id, {}};
    }

    [[nodiscard]] bool request_cancel(ActionId id, std::string reason = "cancelled")
    {
        return queue_terminal_command(id, CommandKind::cancel, std::move(reason));
    }

    [[nodiscard]] bool request_interrupt(ActionId id, std::string reason)
    {
        return queue_terminal_command(id, CommandKind::interrupt, std::move(reason));
    }

    [[nodiscard]] std::optional<ActionInstanceView> find(ActionId id) const
    {
        const auto found = instances_.find(id);
        if (found == instances_.end()) return std::nullopt;
        return view(found->second);
    }

    [[nodiscard]] std::vector<ActionInstanceView> snapshot() const
    {
        std::vector<ActionInstanceView> result;
        result.reserve(instances_.size());
        for (const auto& [id, item] : instances_)
        {
            static_cast<void>(id);
            result.push_back(view(item));
        }
        return result;
    }

    /// Returns each committed terminal transition once; draining is an explicit consumer boundary.
    [[nodiscard]] std::vector<ActionTerminalEvent> drain_terminal_events()
    {
        ensure_mutable();
        if (tick_checkpoint_)
            throw std::logic_error{"Terminal events cannot be drained during a tick transaction"};
        std::vector<ActionTerminalEvent> result;
        result.swap(committed_terminal_events_);
        return result;
    }

    [[nodiscard]] std::optional<core::time::WorldTick> next_completion_tick() const noexcept
    {
        std::optional<core::time::WorldTick> result;
        for (const auto& [id, item] : instances_)
        {
            static_cast<void>(id);
            if (!is_active(item.lifecycle) || !item.target_tick) continue;
            if (!result || *item.target_tick < *result) result = item.target_tick;
        }
        return result;
    }

private:
    friend class ActionSystemPipeline;

    /// Evaluates one T -> T+1 interval into a private staging copy.
    void prepare_tick(const TickContext& context, bool critical_event_before_actions)
    {
        ensure_mutable();
        if (world_.world_clock().now() != context.previous_tick)
            throw std::logic_error{"ActionSystem received a stale WorldTick context"};
        core::time::WorldTick expected{0};
        if (!core::time::try_add(context.previous_tick, 1, expected)
            || expected != context.target_tick)
            throw std::invalid_argument{"ActionSystem requires an exact one-tick interval"};

        staged_instances_ = instances_;
        staged_terminal_events_ = committed_terminal_events_;
        prepared_ = true;
        try
        {
            std::sort(commands_.begin(), commands_.end(),
                [](const Command& lhs, const Command& rhs) {
                    return lhs.sequence < rhs.sequence;
                });
            for (const auto& command : commands_)
            {
                auto found = staged_instances_.find(command.action);
                if (found == staged_instances_.end() || !is_active(found->second.lifecycle))
                    continue;
                terminal(found->second,
                    command.kind == CommandKind::cancel
                        ? ActionLifecycle::cancelled : ActionLifecycle::interrupted,
                    command.reason);
            }

            for (auto& [id, item] : staged_instances_)
            {
                static_cast<void>(id);
                if (!is_active(item.lifecycle)) continue;
                const auto actor_entry = actors_.find(item.actor);
                if (actor_entry == actors_.end() || !actor_entry->second)
                {
                    terminal(item, ActionLifecycle::failed, "actor_not_registered");
                    continue;
                }
                if (item.lifecycle == ActionLifecycle::accepted)
                    item.lifecycle = ActionLifecycle::running;
                if (critical_event_before_actions
                    && item.definition->interruption_policy()
                        == ActionCriticalInterruptionPolicy::interrupt)
                {
                    item.last_processed_tick = context.target_tick;
                    terminal(item, ActionLifecycle::interrupted, "critical_event");
                    continue;
                }
                advance(item, context);
            }
            record_terminal_events(context);
        }
        catch (...)
        {
            rollback_tick();
            throw;
        }
    }

    /// A critical event in the post-simulation phase interrupts opted-in actions.
    void interrupt_critical_actions(const TickContext& context)
    {
        if (!prepared_) return;
        for (auto& [id, item] : staged_instances_)
        {
            static_cast<void>(id);
            if (item.lifecycle == ActionLifecycle::running
                && item.definition->interruption_policy()
                    == ActionCriticalInterruptionPolicy::interrupt)
                terminal(item, ActionLifecycle::interrupted, "critical_event");
        }
        record_terminal_events(context);
    }

    /// No-throw publication after the enclosing pipeline commit succeeds.
    void commit_tick() noexcept
    {
        if (!prepared_) return;
        instances_.swap(staged_instances_);
        staged_instances_.clear();
        committed_terminal_events_.swap(staged_terminal_events_);
        staged_terminal_events_.clear();
        commands_.clear();
        prepared_ = false;
    }

    /// Discards only staged tick work; accepted commands remain queued for retry.
    void rollback_tick() noexcept
    {
        staged_instances_.clear();
        staged_terminal_events_.clear();
        prepared_ = false;
    }

    /// Captures every mutable action-system value before the first tick phase.
    /// Mutations made by event/world systems are therefore reversible on phase failure.
    void begin_tick_transaction()
    {
        if (tick_checkpoint_)
            throw std::logic_error{"ActionSystem tick transaction is already active"};
        tick_checkpoint_.emplace(TickCheckpoint{
            actors_, channel_capacities_, instances_, commands_,
            committed_terminal_events_, next_action_id_, action_ids_exhausted_,
            next_command_sequence_, command_sequences_exhausted_
        });
    }

    /// Called only after the enclosing scheduler/world commit has succeeded.
    void commit_tick_transaction() noexcept
    {
        tick_checkpoint_.reset();
    }

    /// Restores all action mutations made by a failed tick without throwing.
    void rollback_tick_transaction() noexcept
    {
        rollback_tick();
        if (!tick_checkpoint_) return;

        actors_.swap(tick_checkpoint_->actors);
        channel_capacities_.swap(tick_checkpoint_->channel_capacities);
        instances_.swap(tick_checkpoint_->instances);
        commands_.swap(tick_checkpoint_->commands);
        committed_terminal_events_.swap(tick_checkpoint_->committed_terminal_events);
        next_action_id_ = tick_checkpoint_->next_action_id;
        action_ids_exhausted_ = tick_checkpoint_->action_ids_exhausted;
        next_command_sequence_ = tick_checkpoint_->next_command_sequence;
        command_sequences_exhausted_ = tick_checkpoint_->command_sequences_exhausted;
        tick_checkpoint_.reset();
    }

private:
    enum class CommandKind : std::uint8_t { cancel, interrupt };
    struct Command final
    {
        std::uint64_t sequence{0};
        ActionId action;
        CommandKind kind;
        std::string reason;
    };
    struct Instance final
    {
        ActionId id;
        ActorId actor;
        std::shared_ptr<const ActionDefinition> definition;
        ActionPayload payload;
        ActionLifecycle lifecycle;
        core::time::WorldTick start_tick;
        std::optional<core::time::WorldTick> target_tick;
        core::time::WorldTick last_processed_tick;
        std::uint64_t progress;
        std::string terminal_reason;
    };

    struct TickCheckpoint final
    {
        std::map<ActorId, bool> actors;
        std::map<ActorId, std::map<std::string, std::uint32_t, std::less<>>> channel_capacities;
        std::map<ActionId, Instance> instances;
        std::vector<Command> commands;
        std::vector<ActionTerminalEvent> committed_terminal_events;
        std::uint64_t next_action_id;
        bool action_ids_exhausted;
        std::uint64_t next_command_sequence;
        bool command_sequences_exhausted;
    };

    [[nodiscard]] static bool is_active(ActionLifecycle state) noexcept
    {
        return state == ActionLifecycle::accepted || state == ActionLifecycle::running;
    }

    static void terminal(Instance& item, ActionLifecycle state, std::string reason) noexcept
    {
        if (!is_active(item.lifecycle)) return;
        item.lifecycle = state;
        item.terminal_reason = std::move(reason);
    }

    [[nodiscard]] static ActionInstanceView view(const Instance& item)
    {
        return {item.id, item.actor, item.definition->id(),
            item.definition->definition_version(), item.payload,
            item.lifecycle, item.start_tick, item.target_tick,
            item.last_processed_tick, item.progress, item.terminal_reason};
    }

    void require_actor(ActorId actor) const
    {
        const auto found = actors_.find(actor);
        if (!actor || found == actors_.end() || !found->second)
            throw std::invalid_argument{"ActorId is not registered in this WorldInstance"};
    }

    void ensure_mutable() const
    {
        if (prepared_)
            throw std::logic_error{"ActionSystem mutation is not allowed during a prepared tick"};
    }

    [[nodiscard]] bool queue_terminal_command(
        ActionId id, CommandKind kind, std::string reason)
    {
        ensure_mutable();
        const auto found = instances_.find(id);
        if (found == instances_.end() || !is_active(found->second.lifecycle)) return false;
        if (reason.empty()) reason = kind == CommandKind::cancel ? "cancelled" : "interrupted";
        if (command_sequences_exhausted_) return false;
        const auto sequence = next_command_sequence_;
        if (next_command_sequence_ == std::numeric_limits<std::uint64_t>::max())
            command_sequences_exhausted_ = true;
        else
            ++next_command_sequence_;
        commands_.push_back({sequence, id, kind, std::move(reason)});
        return true;
    }

    void record_terminal_events(const TickContext& context)
    {
        for (const auto& [id, item] : staged_instances_)
        {
            const auto previous = instances_.find(id);
            if (previous == instances_.end() || !is_active(previous->second.lifecycle)
                || is_active(item.lifecycle))
                continue;
            const auto already_recorded = std::find_if(
                staged_terminal_events_.begin(), staged_terminal_events_.end(),
                [id](const ActionTerminalEvent& event) { return event.action == id; });
            if (already_recorded != staged_terminal_events_.end()) continue;
            staged_terminal_events_.push_back(ActionTerminalEvent{
                item.id, item.actor, item.definition->id(),
                item.definition->definition_version(), item.lifecycle,
                context.target_tick, item.terminal_reason, item.payload
            });
        }
    }

    void advance(Instance& item, const TickContext& context)
    {
        if (const auto* fixed = std::get_if<FixedActionDuration>(&item.definition->duration()))
        {
            core::time::WorldTick elapsed{0};
            if (!core::time::try_subtract(context.target_tick, item.start_tick, elapsed))
            {
                terminal(item, ActionLifecycle::failed, "tick_regression");
                return;
            }
            item.progress = std::min(elapsed, fixed->ticks);
            item.last_processed_tick = context.target_tick;
            if (context.target_tick >= *item.target_tick)
                terminal(item, ActionLifecycle::completed, "fixed_duration_reached");
            return;
        }

        const auto& variable = std::get<VariableActionDuration>(item.definition->duration());
        ActionProgressResult result;
        try
        {
            result = variable.advance(ActionProgressContext{
                item.actor, item.id, context.previous_tick,
                context.target_tick, item.progress,
                item.payload.schema_version,
                std::span<const std::byte>{item.payload.bytes}
            });
        }
        catch (const std::exception& error)
        {
            terminal(item, ActionLifecycle::failed, error.what());
            return;
        }
        catch (...)
        {
            terminal(item, ActionLifecycle::failed, "unknown_progress_callback_failure");
            return;
        }
        if (!result.succeeded)
        {
            terminal(item, ActionLifecycle::failed,
                result.message.empty() ? "progress_callback_failed" : result.message);
            return;
        }
        if (result.progress < item.progress)
        {
            terminal(item, ActionLifecycle::failed, "progress_regression");
            return;
        }
        item.progress = result.progress;
        item.last_processed_tick = context.target_tick;
        if (result.completed)
            terminal(item, ActionLifecycle::completed, "variable_condition_reached");
    }

    WorldInstance& world_;
    std::map<ActorId, bool> actors_;
    std::map<ActorId, std::map<std::string, std::uint32_t, std::less<>>> channel_capacities_;
    std::map<ActionId, Instance> instances_;
    std::map<ActionId, Instance> staged_instances_;
    std::vector<Command> commands_;
    std::vector<ActionTerminalEvent> committed_terminal_events_;
    std::vector<ActionTerminalEvent> staged_terminal_events_;
    std::uint64_t next_action_id_{1};
    bool action_ids_exhausted_{false};
    std::uint64_t next_command_sequence_{1};
    bool command_sequences_exhausted_{false};
    bool prepared_{false};
    std::optional<TickCheckpoint> tick_checkpoint_;
};

} // namespace eldoria::simulation
