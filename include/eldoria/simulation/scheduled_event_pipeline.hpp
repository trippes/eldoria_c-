#pragma once

#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/simulation_scheduler.hpp"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace eldoria::simulation
{

/// Pipeline adapter that runs scheduled events in the two event phases.
/// The scheduler checkpoint is restored for any phase failure. Commit failures
/// retain claimed records and expose the pre-tick checkpoint for explicit recovery.
class ScheduledEventPipeline : public SimulationPipeline
{
public:
    using CommitCallback = std::function<PipelineOperationResult(const TickContext&)>;
    using CriticalEventClassifier =
        std::function<bool(const TickContext&, const EventRecord&)>;

    ScheduledEventPipeline(
        SimulationScheduler& scheduler,
        const EventHandlerRegistry& handlers,
        CommitCallback commit_callback = {},
        CriticalEventClassifier critical_event_classifier = {})
        : scheduler_{scheduler}
        , handlers_{handlers}
        , commit_callback_{std::move(commit_callback)}
        , critical_event_classifier_{std::move(critical_event_classifier)}
    {
    }

    [[nodiscard]] PipelineOperationResult execute_phase(
        TickPhase phase,
        const TickContext& context) override
    {
        if (phase == TickPhase::input_command_boundary)
        {
            checkpoint_ = scheduler_;
            claimed_.clear();
            critical_event_seen_ = false;
            scheduler_.begin_tick(context.target_tick);
            return PipelineOperationResult::success();
        }

        scheduler_.enter_phase(to_scheduler_phase(phase));
        if (phase != TickPhase::due_events
            && phase != TickPhase::post_simulation_events)
        {
            return PipelineOperationResult::success();
        }

        const auto events = scheduler_.take_due_events();
        // Classify each event immediately before its handler. Earlier handlers
        // in the deterministic batch may legitimately change world context.
        const auto before_handler = [this](
            const TickContext& event_context, const EventRecord& event)
        {
            if (critical_event_classifier_
                && critical_event_classifier_(event_context, event))
            {
                critical_event_seen_ = true;
            }
        };
        auto result = handlers_.dispatch(context, events, before_handler);
        if (!result.succeeded)
        {
            return result;
        }
        for (const auto& event : events)
        {
            claimed_.push_back(event.id);
        }
        return PipelineOperationResult::success();
    }

    [[nodiscard]] PipelineOperationResult commit_tick(
        const TickContext& context) override
    {
        if (commit_callback_)
        {
            auto result = commit_callback_(context);
            if (!result.succeeded)
            {
                return result;
            }
        }

        for (const auto id : claimed_)
        {
            scheduler_.complete(id);
        }
        scheduler_.finish_tick();
        checkpoint_.reset();
        claimed_.clear();
        return PipelineOperationResult::success();
    }

    void rollback_tick(const TickContext&) noexcept override
    {
        if (checkpoint_)
        {
            scheduler_.swap(*checkpoint_);
        }
        checkpoint_.reset();
        claimed_.clear();
        critical_event_seen_ = false;
    }

    [[nodiscard]] const std::optional<SimulationScheduler>&
    pre_tick_checkpoint() const noexcept
    {
        return checkpoint_;
    }

    [[nodiscard]] virtual std::optional<core::time::WorldTick>
    next_scheduled_tick() const noexcept
    {
        return scheduler_.next_scheduled_tick();
    }

    [[nodiscard]] bool critical_event_seen_this_tick() const noexcept
    {
        return critical_event_seen_;
    }

private:
    [[nodiscard]] static EventSchedulingPhase to_scheduler_phase(TickPhase phase)
    {
        switch (phase)
        {
        case TickPhase::input_command_boundary:
            return EventSchedulingPhase::input_command_boundary;
        case TickPhase::due_events:
            return EventSchedulingPhase::due_events;
        case TickPhase::world_state_transitions:
            return EventSchedulingPhase::world_state_transitions;
        case TickPhase::actors_and_continuous_simulation:
            return EventSchedulingPhase::actors_and_continuous_simulation;
        case TickPhase::actions_and_activities:
            return EventSchedulingPhase::actions_and_activities;
        case TickPhase::post_simulation_events:
            return EventSchedulingPhase::post_simulation_events;
        case TickPhase::validation_and_commit:
            return EventSchedulingPhase::validation_and_commit;
        }
        throw std::invalid_argument{"Invalid tick phase"};
    }

    SimulationScheduler& scheduler_;
    const EventHandlerRegistry& handlers_;
    CommitCallback commit_callback_;
    CriticalEventClassifier critical_event_classifier_;
    std::optional<SimulationScheduler> checkpoint_;
    std::vector<EventId> claimed_;
    bool critical_event_seen_{false};
};

} // namespace eldoria::simulation
