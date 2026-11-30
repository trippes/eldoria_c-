#include "eldoria/simulation/simulation_pipeline.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <stdexcept>
#include <utility>

namespace eldoria::simulation
{
namespace
{

[[nodiscard]] bool valid_system_id(const std::string& id) noexcept
{
    if (id.empty())
    {
        return false;
    }

    for (const unsigned char character : id)
    {
        const bool alphanumeric =
            (character >= static_cast<unsigned char>('a')
                && character <= static_cast<unsigned char>('z'))
            || (character >= static_cast<unsigned char>('A')
                && character <= static_cast<unsigned char>('Z'))
            || (character >= static_cast<unsigned char>('0')
                && character <= static_cast<unsigned char>('9'));
        if (!alphanumeric && character != static_cast<unsigned char>('.')
            && character != static_cast<unsigned char>('_')
            && character != static_cast<unsigned char>('-'))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr bool valid_phase(TickPhase phase) noexcept
{
    return static_cast<std::uint8_t>(phase)
        <= static_cast<std::uint8_t>(TickPhase::validation_and_commit);
}

[[nodiscard]] bool comes_before(
    const SimulationSystemDescriptor& left,
    const SimulationSystemDescriptor& right) noexcept
{
    if (left.phase != right.phase)
    {
        return static_cast<std::uint8_t>(left.phase)
            < static_cast<std::uint8_t>(right.phase);
    }
    if (left.priority != right.priority)
    {
        return left.priority < right.priority;
    }
    return left.id < right.id;
}

} // namespace

PipelineOperationResult PipelineOperationResult::success()
{
    return {};
}

PipelineOperationResult PipelineOperationResult::failure(std::string message)
{
    return PipelineOperationResult{false, std::move(message)};
}

void SimulationPipeline::register_system(
    SimulationSystemDescriptor descriptor,
    SimulationSystemCallback callback)
{
    if (executing_)
    {
        throw std::logic_error{
            "Simulation systems cannot be registered while a tick is executing"};
    }
    if (!valid_system_id(descriptor.id))
    {
        throw std::invalid_argument{
            "Simulation system ID must be a non-empty ASCII identifier "
            "containing only letters, digits, '.', '_' or '-'"};
    }
    if (!valid_phase(descriptor.phase))
    {
        throw std::invalid_argument{"Simulation system has an invalid tick phase"};
    }
    if (!callback)
    {
        throw std::invalid_argument{"Simulation system callback cannot be empty"};
    }

    const auto duplicate = std::find_if(
        systems_.begin(),
        systems_.end(),
        [&descriptor](const RegisteredSystem& system)
        {
            return system.descriptor.id == descriptor.id;
        });
    if (duplicate != systems_.end())
    {
        throw std::logic_error{
            "Duplicate simulation system ID: " + descriptor.id};
    }

    systems_.push_back(RegisteredSystem{
        std::move(descriptor),
        std::move(callback)
    });
    std::sort(
        systems_.begin(),
        systems_.end(),
        [](const RegisteredSystem& left, const RegisteredSystem& right)
        {
            return comes_before(left.descriptor, right.descriptor);
        });
}

std::vector<SimulationSystemDescriptor>
SimulationPipeline::registered_system_order() const
{
    std::vector<SimulationSystemDescriptor> result;
    result.reserve(systems_.size());
    for (const auto& system : systems_)
    {
        result.push_back(system.descriptor);
    }
    return result;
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

void SimulationPipeline::rollback_tick(const TickContext&) noexcept
{
}

TickExecutionResult SimulationPipeline::execute_tick(const TickContext& context)
{
    if (executing_)
    {
        return {
            TickExecutionStatus::phase_failed,
            "SimulationPipeline does not permit reentrant tick execution"
        };
    }

    executing_ = true;
    struct ExecutionGuard final
    {
        bool& executing;
        ~ExecutionGuard() { executing = false; }
    } guard{executing_};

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
            auto phase_result = execute_phase(phase, context);
            if (!phase_result.succeeded)
            {
                rollback_tick(context);
                return {
                    TickExecutionStatus::phase_failed,
                    phase_result.message.empty()
                        ? "Simulation pipeline phase failed"
                        : std::move(phase_result.message)
                };
            }

            for (const auto& system : systems_)
            {
                if (system.descriptor.phase != phase)
                {
                    continue;
                }

                auto system_result = system.callback(context);
                if (!system_result.succeeded)
                {
                    rollback_tick(context);
                    return {
                        TickExecutionStatus::phase_failed,
                        system_result.message.empty()
                            ? "Simulation system failed: " + system.descriptor.id
                            : std::move(system_result.message)
                    };
                }
            }
        }
        catch (const std::exception& exception)
        {
            rollback_tick(context);
            return {
                TickExecutionStatus::phase_failed,
                exception.what()
            };
        }
        catch (...)
        {
            rollback_tick(context);
            return {
                TickExecutionStatus::phase_failed,
                "Simulation pipeline phase or system raised an unknown exception"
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
