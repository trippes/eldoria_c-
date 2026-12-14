#pragma once

#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/simulation_scheduler.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace eldoria::simulation
{

/// A fully prepared state transaction. Publishing is a no-fail operation.
class PreparedTickCommit
{
  public:
    virtual ~PreparedTickCommit() = default;
    virtual void publish() noexcept = 0;
};

struct PreparedTickCommitResult final
{
    std::unique_ptr<PreparedTickCommit> prepared;
    std::string message;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return prepared != nullptr;
    }

    [[nodiscard]] static PreparedTickCommitResult success(std::unique_ptr<PreparedTickCommit> value)
    {
        return {std::move(value), {}};
    }

    [[nodiscard]] static PreparedTickCommitResult failure(std::string reason)
    {
        return {nullptr, std::move(reason)};
    }
};

/// Pipeline adapter that runs scheduled events in the two event phases.
/// The scheduler checkpoint is restored for any phase failure. Commit failures
/// retain claimed records and expose the pre-tick checkpoint for explicit recovery.
class ScheduledEventPipeline : public SimulationPipeline
{
  public:
    using CommitCallback = std::function<PipelineOperationResult(const TickContext &)>;
    using CriticalEventClassifier = std::function<bool(const TickContext &, const EventRecord &)>;
    using PrepareCommitCallback = std::function<PreparedTickCommitResult(const TickContext &)>;
    using PrepareDispatchedEventsCommitCallback =
        std::function<PreparedTickCommitResult(const TickContext &, std::span<const EventRecord>)>;

    ScheduledEventPipeline(SimulationScheduler &scheduler, const EventHandlerRegistry &handlers,
                           CommitCallback commit_callback = {},
                           CriticalEventClassifier critical_event_classifier = {},
                           PrepareCommitCallback prepare_commit_callback = {},
                           PrepareDispatchedEventsCommitCallback
                               prepare_dispatched_events_commit_callback = {})
        : scheduler_{scheduler}, handlers_{handlers}, commit_callback_{std::move(commit_callback)},
          critical_event_classifier_{std::move(critical_event_classifier)},
          prepare_commit_callback_{std::move(prepare_commit_callback)},
          prepare_dispatched_events_commit_callback_{
              std::move(prepare_dispatched_events_commit_callback)}
    {
        if (commit_callback_ &&
            (prepare_commit_callback_ || prepare_dispatched_events_commit_callback_))
        {
            throw std::invalid_argument{"Choose either legacy commit or prepared commit callback"};
        }
    }

    [[nodiscard]] PipelineOperationResult execute_phase(TickPhase phase,
                                                        const TickContext &context) override
    {
        if (phase == TickPhase::input_command_boundary)
        {
            checkpoint_ = scheduler_;
            claimed_.clear();
            dispatched_events_.clear();
            critical_event_seen_ = false;
            scheduler_.begin_tick(context.target_tick);
            return PipelineOperationResult::success();
        }

        scheduler_.enter_phase(to_scheduler_phase(phase));
        if (phase != TickPhase::due_events && phase != TickPhase::post_simulation_events)
        {
            return PipelineOperationResult::success();
        }

        const auto events = scheduler_.take_due_events();
        // Classify each event immediately before its handler. Earlier handlers
        // in the deterministic batch may legitimately change world context.
        const auto before_handler =
            [this](const TickContext &event_context, const EventRecord &event)
        {
            if (critical_event_classifier_ && critical_event_classifier_(event_context, event))
            {
                critical_event_seen_ = true;
            }
        };
        auto result = handlers_.dispatch(context, events, before_handler);
        if (!result.succeeded)
        {
            return result;
        }
        for (const auto &event : events)
        {
            claimed_.push_back(event.id);
            dispatched_events_.push_back(event);
        }
        return PipelineOperationResult::success();
    }

    [[nodiscard]] PipelineOperationResult commit_tick(const TickContext &context) override
    {
        // Validate the scheduler's post-commit state before any world-state
        // publication. The final scheduler swap is noexcept.
        SimulationScheduler candidate = scheduler_;
        try
        {
            for (const auto id : claimed_)
            {
                candidate.complete(id);
            }
            candidate.finish_tick();
        }
        catch (const std::exception &error)
        {
            return PipelineOperationResult::failure(
                std::string{"Scheduler commit candidate rejected: "} + error.what());
        }

        std::vector<std::unique_ptr<PreparedTickCommit>> prepared_commits;
        if (prepare_commit_callback_)
        {
            PreparedTickCommitResult prepared;
            try
            {
                prepared = prepare_commit_callback_(context);
            }
            catch (const std::exception &error)
            {
                return PipelineOperationResult::failure(
                    std::string{"Tick commit preparation failed: "} + error.what());
            }
            if (!prepared.succeeded())
            {
                return PipelineOperationResult::failure(
                    prepared.message.empty() ? "Tick commit preparation failed" : prepared.message);
            }
            prepared_commits.push_back(std::move(prepared.prepared));
        }

        if (prepare_dispatched_events_commit_callback_)
        {
            PreparedTickCommitResult prepared;
            try
            {
                prepared = prepare_dispatched_events_commit_callback_(context, dispatched_events_);
            }
            catch (const std::exception &error)
            {
                return PipelineOperationResult::failure(
                    std::string{"Dispatched event receipt preparation failed: "} + error.what());
            }
            if (!prepared.succeeded())
            {
                return PipelineOperationResult::failure(
                    prepared.message.empty() ? "Dispatched event receipt preparation failed"
                                             : prepared.message);
            }
            prepared_commits.push_back(std::move(prepared.prepared));
        }

        if (!prepared_commits.empty())
        {
            // Every participant has staged successfully. Publication is a
            // no-fail bundle and precedes the no-fail scheduler swap.
            for (auto &prepared : prepared_commits)
            {
                prepared->publish();
            }
        }
        else if (commit_callback_)
        {
            // Legacy callback: callers must provide their own transactional
            // failure behavior. GY-09 state commits use prepared callbacks.
            auto result = commit_callback_(context);
            if (!result.succeeded)
            {
                return result;
            }
        }

        scheduler_.swap(candidate);
        checkpoint_.reset();
        claimed_.clear();
        dispatched_events_.clear();
        return PipelineOperationResult::success();
    }

    void rollback_tick(const TickContext &) noexcept override
    {
        if (checkpoint_)
        {
            scheduler_.swap(*checkpoint_);
        }
        checkpoint_.reset();
        claimed_.clear();
        dispatched_events_.clear();
        critical_event_seen_ = false;
    }

    [[nodiscard]] const std::optional<SimulationScheduler> &pre_tick_checkpoint() const noexcept
    {
        return checkpoint_;
    }

    [[nodiscard]] virtual std::optional<core::time::WorldTick> next_scheduled_tick() const noexcept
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

    SimulationScheduler &scheduler_;
    const EventHandlerRegistry &handlers_;
    CommitCallback commit_callback_;
    CriticalEventClassifier critical_event_classifier_;
    PrepareCommitCallback prepare_commit_callback_;
    PrepareDispatchedEventsCommitCallback prepare_dispatched_events_commit_callback_;
    std::optional<SimulationScheduler> checkpoint_;
    std::vector<EventId> claimed_;
    std::vector<EventRecord> dispatched_events_;
    bool critical_event_seen_{false};
};

} // namespace eldoria::simulation
