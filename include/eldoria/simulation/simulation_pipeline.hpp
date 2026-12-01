#pragma once

#include "eldoria/core/time/world_tick.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <ratio>
#include <string>
#include <vector>

namespace eldoria::simulation
{

class WorldClock;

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

/// Stable, explicit system ordering metadata. IDs are restricted to ASCII.
struct SimulationSystemDescriptor final
{
    std::string id;
    TickPhase phase{TickPhase::input_command_boundary};
    std::int32_t priority{0};

    [[nodiscard]] friend bool operator==(
        const SimulationSystemDescriptor&,
        const SimulationSystemDescriptor&) = default;
};

/// Result returned by a phase, system, or commit operation.
struct PipelineOperationResult final
{
    bool succeeded{true};
    std::string message;

    [[nodiscard]] static PipelineOperationResult success();
    [[nodiscard]] static PipelineOperationResult failure(std::string message);
};

using SimulationSystemCallback =
    std::function<PipelineOperationResult(const TickContext&)>;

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

/// Executes the fixed phase sequence and registered systems in stable order.
///
/// System callbacks are non-owning with respect to any captured objects; those
/// objects must outlive the pipeline. Registration order and callable address
/// never participate in ordering. IDs must be unique ASCII identifiers.
class SimulationPipeline
{
public:
    virtual ~SimulationPipeline() = default;

    /// Optional World Instance clock binding; null means the pipeline is unbound.
    [[nodiscard]] virtual const WorldClock* world_clock_binding() const noexcept
    {
        return nullptr;
    }

    /// Registers a system. Lower priority values run first; ties are resolved
    /// by ascending stable ID. Duplicate IDs and invalid descriptors throw.
    void register_system(
        SimulationSystemDescriptor descriptor,
        SimulationSystemCallback callback);

    /// Returns the deterministic execution order, without exposing callbacks.
    [[nodiscard]] std::vector<SimulationSystemDescriptor>
    registered_system_order() const;

    /// Executes one phase boundary hook. The default is an empty phase,
    /// preserving the time-core-only configuration before gameplay systems exist.
    [[nodiscard]] virtual PipelineOperationResult execute_phase(
        TickPhase phase,
        const TickContext& context);

    /// Publishes staged changes. Override when a world state is present.
    [[nodiscard]] virtual PipelineOperationResult commit_tick(
        const TickContext& context);

    /// Called when phase evaluation fails. Transactional pipelines override
    /// this hook to restore staged state. Commit failures deliberately do not
    /// invoke rollback because commit may have produced irreversible effects.
    virtual void rollback_tick(const TickContext& context) noexcept;

    /// Runs all seven phases in their fixed order, registered systems within
    /// each phase, then exactly one commit attempt.
    [[nodiscard]] TickExecutionResult execute_tick(const TickContext& context);

private:
    struct RegisteredSystem final
    {
        SimulationSystemDescriptor descriptor;
        SimulationSystemCallback callback;
    };

    std::vector<RegisteredSystem> systems_;
    bool executing_{false};
};

} // namespace eldoria::simulation
