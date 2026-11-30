#include "eldoria/simulation/simulation_pipeline.hpp"

#include <array>
#include <exception>
#include <utility>

namespace eldoria::simulation
{

PipelineOperationResult PipelineOperationResult::success()
{
    return {};
}

PipelineOperationResult PipelineOperationResult::failure(std::string message)
{
    return PipelineOperationResult{false, std::move(message)};
}

PipelineOperationResult SimulationPipeline::execute_phase(
    TickPhase,
    const TickContext&)
{
    return PipelineOperationResult::success();
}

PipelineOperationResult SimulationPipeline::commit_tick(const TickContext&)
{
    return PipelineOperationResult::success();
}

TickExecutionResult SimulationPipeline::execute_tick(const TickContext& context)
{
    constexpr std::array phases{
        TickPhase::input_command_boundary,
        TickPhase::due_events,
        TickPhase::world_state_transitions,
        TickPhase::actors_and_continuous_simulation,
        TickPhase::actions_and_activities,
        TickPhase::post_simulation_events,
        TickPhase::validation_and_commit
    };

    for (const auto phase : phases)
    {
        try
        {
            auto result = execute_phase(phase, context);
            if (!result.succeeded)
            {
                return {
                    TickExecutionStatus::phase_failed,
                    result.message.empty()
                        ? "Simulation pipeline phase failed"
                        : std::move(result.message)
                };
            }
        }
        catch (const std::exception& exception)
        {
            return {
                TickExecutionStatus::phase_failed,
                exception.what()
            };
        }
        catch (...)
        {
            return {
                TickExecutionStatus::phase_failed,
                "Simulation pipeline phase raised an unknown exception"
            };
        }
    }

    try
    {
        auto result = commit_tick(context);
        if (!result.succeeded)
        {
            return {
                TickExecutionStatus::commit_failed,
                result.message.empty()
                    ? "Simulation pipeline commit failed"
                    : std::move(result.message)
            };
        }
    }
    catch (const std::exception& exception)
    {
        return {
            TickExecutionStatus::commit_failed,
            exception.what()
        };
    }
    catch (...)
    {
        return {
            TickExecutionStatus::commit_failed,
            "Simulation pipeline commit raised an unknown exception"
        };
    }

    return {};
}

} // namespace eldoria::simulation
