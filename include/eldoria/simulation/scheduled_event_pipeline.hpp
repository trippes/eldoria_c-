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

    ScheduledEventPipeline(
        SimulationScheduler& scheduler,
        const EventHandlerRegistry& handlers,
        CommitCallback commit_callback = {})
        : scheduler_{scheduler}
        , handlers_{handlers}
        , commit_callback_{std::move(commit_callback)}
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
        auto result = handlers_.dispatch(context, events);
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
    }

    [[nodiscard]] const std::optional<SimulationScheduler>&
    pre_tick_checkpoint() const noexcept
    {
        return checkpoint_;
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
    std::optional<SimulationScheduler> checkpoint_;
    std::vector<EventId> claimed_;
};

} // namespace eldoria::simulation
