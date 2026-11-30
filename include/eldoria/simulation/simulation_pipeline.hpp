#pragma once

#include "eldoria/core/time/world_tick.hpp"

#include <chrono>
#include <cstdint>
#include <ratio>
#include <string>

namespace eldoria::simulation
{

/// Exact fixed simulation duration: one sixtieth of a second.
using SimulationStep = std::chrono::duration<
    std::uint64_t,
    std::ratio<1, core::time::ticks_per_real_second>>;

/// Immutable-to-consumers description of one T -> T+1 simulation step.
struct TickContext final
{
    core::time::WorldTick previous_tick;
    core::time::WorldTick target_tick;
    SimulationStep fixed_step{1};
};

/// The seven ordered phases that make up one simulation tick.
enum class TickPhase : std::uint8_t
{
    input_command_boundary,
    due_events,
    world_state_transitions,
    actors_and_continuous_simulation,
    actions_and_activities,
    post_simulation_events,
    validation_and_commit
};

/// Result returned by a phase or commit operation.
struct PipelineOperationResult final
{
    bool succeeded{true};
    std::string message;

    [[nodiscard]] static PipelineOperationResult success();
    [[nodiscard]] static PipelineOperationResult failure(std::string message);
};

enum class TickExecutionStatus : std::uint8_t
{
    succeeded,
    phase_failed,
    commit_failed
};

/// Result of running all phases and the final commit operation.
struct TickExecutionResult final
{
    TickExecutionStatus status{TickExecutionStatus::succeeded};
    std::string message;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return status == TickExecutionStatus::succeeded;
    }
};

/// Executes the fixed phase sequence for one tick.
///
/// Phase implementations must only evaluate and stage changes. They must not
/// publish changes to shared world state. commit_tick() is called only after
/// every phase, including validation, succeeds. A failed commit is considered
/// potentially partial and must never be retried automatically.
class SimulationPipeline
{
public:
    virtual ~SimulationPipeline() = default;

    /// Executes one phase. The default implementation is an empty phase,
    /// allowing the time core to run before gameplay systems are registered.
    [[nodiscard]] virtual PipelineOperationResult execute_phase(
        TickPhase phase,
        const TickContext& context);

    /// Publishes the staged changes. Override when a world state is present.
    [[nodiscard]] virtual PipelineOperationResult commit_tick(
        const TickContext& context);

    /// Runs the seven phases in their fixed architecture-defined order,
    /// followed by exactly one commit attempt.
    [[nodiscard]] TickExecutionResult execute_tick(const TickContext& context);
};

} // namespace eldoria::simulation
