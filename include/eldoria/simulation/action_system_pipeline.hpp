#pragma once

#include "eldoria/simulation/action_system.hpp"
#include "eldoria/simulation/scheduled_event_pipeline.hpp"

#include <algorithm>
#include <optional>

namespace eldoria::simulation
{

/// Binds one WorldInstance ActionSystem into the existing seven-phase event pipeline.
class ActionSystemPipeline final : public ScheduledEventPipeline
{
public:
    ActionSystemPipeline(
        WorldInstance& world,
        SimulationScheduler& scheduler,
        const EventHandlerRegistry& handlers,
        CommitCallback commit_callback = {},
        CriticalEventClassifier critical_event_classifier = {})
        : ScheduledEventPipeline{
            scheduler, handlers, std::move(commit_callback),
            std::move(critical_event_classifier)}
        , world_{world}
        , actions_{world}
    {
        register_system(
            {"eldoria.action-system", TickPhase::actions_and_activities, 0},
            [this](const TickContext& context)
            {
                actions_.prepare_tick(context, critical_before_actions_);
                return PipelineOperationResult::success();
            });
    }

    [[nodiscard]] const WorldClock* world_clock_binding() const noexcept override
    {
        return &world_.world_clock();
    }

    [[nodiscard]] ActionSystem& actions() noexcept { return actions_; }
    [[nodiscard]] const ActionSystem& actions() const noexcept { return actions_; }

    [[nodiscard]] PipelineOperationResult execute_phase(
        TickPhase phase, const TickContext& context) override
    {
        if (phase == TickPhase::input_command_boundary)
        {
            critical_before_actions_ = false;
            actions_.begin_tick_transaction();
        }

        auto result = ScheduledEventPipeline::execute_phase(phase, context);
        if (!result.succeeded) return result;

        if (phase == TickPhase::due_events && critical_event_seen_this_tick())
            critical_before_actions_ = true;

        if (phase == TickPhase::post_simulation_events && critical_event_seen_this_tick())
            actions_.interrupt_critical_actions(context);

        return PipelineOperationResult::success();
    }

    [[nodiscard]] PipelineOperationResult commit_tick(const TickContext& context) override
    {
        PipelineOperationResult result;
        try
        {
            result = ScheduledEventPipeline::commit_tick(context);
        }
        catch (...)
        {
            actions_.rollback_tick_transaction();
            throw;
        }
        if (!result.succeeded)
        {
            actions_.rollback_tick_transaction();
            return result;
        }

        actions_.commit_tick();
        actions_.commit_tick_transaction();
        return result;
    }

    void rollback_tick(const TickContext& context) noexcept override
    {
        ScheduledEventPipeline::rollback_tick(context);
        actions_.rollback_tick_transaction();
        critical_before_actions_ = false;
    }

    [[nodiscard]] std::optional<core::time::WorldTick>
    next_scheduled_tick() const noexcept override
    {
        auto next = ScheduledEventPipeline::next_scheduled_tick();
        const auto action_tick = actions_.next_completion_tick();
        if (action_tick && (!next || *action_tick < *next)) next = action_tick;
        return next;
    }

private:
    WorldInstance& world_;
    ActionSystem actions_;
    bool critical_before_actions_{false};
};

} // namespace eldoria::simulation
