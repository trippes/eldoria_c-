#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/core/time/monotonic_clock.hpp"
#include "eldoria/simulation/action_system_persistence.hpp"
#include "eldoria/simulation/action_system_pipeline.hpp"
#include "eldoria/simulation/persistence/deterministic_rng_registry.hpp"
#include "eldoria/simulation/persistence/save_game.hpp"
#include "eldoria/simulation/persistence/snapshot_participant.hpp"
#include "eldoria/simulation/simulation_runtime.hpp"
#include <memory>
#include <string_view>
namespace eldoria::simulation::persistence
{
class Gy09WorldSession;
class Gy09WorldSessionSlot;
/// Owns a fully staged world session. Its internal references remain stable for its lifetime.
class WorldSession final
{
    friend class Gy09WorldSession;

  public:
    WorldSession(const WorldSession &) = delete;
    WorldSession &operator=(const WorldSession &) = delete;
    [[nodiscard]] static std::unique_ptr<WorldSession>
    restore(std::shared_ptr<const WorldDefinition> definition, const SaveGame &save,
            EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
            core::time::MonotonicClock *monotonic_clock = nullptr,
            SnapshotParticipantRegistry participant_registry = {});
    [[nodiscard]] SaveGame snapshot() const;
    [[nodiscard]] core::Result<void>
    register_snapshot_participant(std::unique_ptr<SnapshotParticipant> participant);
    [[nodiscard]] SnapshotParticipant *
    find_snapshot_participant(std::string_view participant_id) noexcept;
    [[nodiscard]] const SnapshotParticipant *
    find_snapshot_participant(std::string_view participant_id) const noexcept;
    [[nodiscard]] WorldInstance &world() noexcept
    {
        return *world_;
    }
    [[nodiscard]] const WorldInstance &world() const noexcept
    {
        return *world_;
    }
    [[nodiscard]] SimulationRuntime &runtime() noexcept
    {
        return *runtime_;
    }
    [[nodiscard]] ActionSystem &actions() noexcept
    {
        return pipeline_->actions();
    }
    [[nodiscard]] SimulationScheduler &scheduler() noexcept
    {
        return scheduler_;
    }
    [[nodiscard]] std::vector<RngState> rng_streams() const
    {
        return rng_streams_.snapshot();
    }
    [[nodiscard]] DeterministicRng &rng_stream(const std::string &id)
    {
        return rng_streams_.at(id);
    }
    void register_rng_stream(std::string id, std::uint64_t seed, std::uint64_t stream_id = 0)
    {
        rng_streams_.register_stream(std::move(id), seed, stream_id);
    }

  private:
    WorldSession(std::shared_ptr<const WorldDefinition>, const SaveGame &, EventHandlerRegistry,
                 ActionDefinitionRegistry, core::time::MonotonicClock *,
                 SnapshotParticipantRegistry);
    std::unique_ptr<WorldInstance> world_;
    SimulationScheduler scheduler_;
    EventHandlerRegistry handlers_;
    ActionDefinitionRegistry action_definitions_;
    std::unique_ptr<ActionSystemPipeline> pipeline_;
    std::unique_ptr<SimulationRuntime> runtime_;
    DeterministicRngStreamRegistry rng_streams_;
    SnapshotParticipantRegistry participant_registry_;
    std::vector<std::unique_ptr<SnapshotParticipant>> participants_;
    std::vector<ParticipantState> opaque_optional_participants_;
};
/// Swaps the active session only after file decode and complete staging restore succeed.
class WorldSessionSlot final
{
    friend class Gy09WorldSessionSlot;

  public:
    [[nodiscard]] WorldSession *get() noexcept
    {
        return active_.get();
    }
    [[nodiscard]] const WorldSession *get() const noexcept
    {
        return active_.get();
    }
    void save(const std::filesystem::path &path) const;
    [[nodiscard]] PersistenceStatus try_save(const std::filesystem::path &path) const noexcept;
    void load(const std::filesystem::path &path, std::shared_ptr<const WorldDefinition> definition,
              EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
              core::time::MonotonicClock *monotonic_clock = nullptr,
              SnapshotParticipantRegistry participant_registry = {});
    [[nodiscard]] PersistenceStatus
    try_load(const std::filesystem::path &path, std::shared_ptr<const WorldDefinition> definition,
             EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
             core::time::MonotonicClock *monotonic_clock = nullptr,
             SnapshotParticipantRegistry participant_registry = {}) noexcept;

  private:
    std::unique_ptr<WorldSession> active_;
};
} // namespace eldoria::simulation::persistence
