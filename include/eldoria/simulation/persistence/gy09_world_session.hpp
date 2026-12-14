#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/simulation/gy09_world_context.hpp"
#include "eldoria/simulation/persistence/world_session.hpp"

#include <memory>

namespace eldoria::simulation::persistence
{

/// Composition and persistence adapter for the existing WorldSession.
class Gy09WorldSession final
{
  public:
    [[nodiscard]] static core::Result<std::unique_ptr<Gy09WorldSession>>
    create(std::unique_ptr<WorldSession> session, std::shared_ptr<const Gy09WorldContext> context);

    [[nodiscard]] static SnapshotParticipantRegistry
    participant_registry(std::shared_ptr<const Gy09WorldContext> context,
                         SnapshotParticipantRegistry base = {});

    [[nodiscard]] SaveGame snapshot() const;

    [[nodiscard]] WorldSession &session() noexcept
    {
        return *session_;
    }

    [[nodiscard]] const WorldSession &session() const noexcept
    {
        return *session_;
    }

    [[nodiscard]] const Gy09WorldContext &context() const noexcept
    {
        return *context_;
    }

  private:
    Gy09WorldSession(std::unique_ptr<WorldSession> session,
                     std::shared_ptr<const Gy09WorldContext> context);

    std::unique_ptr<WorldSession> session_;
    std::shared_ptr<const Gy09WorldContext> context_;
};

/// Uses WorldSessionSlot for staging restore; active state is swapped only
/// after the GY-09 participant and composition fingerprint validate.
class Gy09WorldSessionSlot final
{
  public:
    [[nodiscard]] WorldSession *get() noexcept;
    [[nodiscard]] const WorldSession *get() const noexcept;

    [[nodiscard]] core::Result<bool> set(std::unique_ptr<WorldSession> session,
                                         std::shared_ptr<const Gy09WorldContext> context);

    void save(const std::filesystem::path &path) const;
    [[nodiscard]] PersistenceStatus try_save(const std::filesystem::path &path) const noexcept;

    void load(const std::filesystem::path &path, std::shared_ptr<const Gy09WorldContext> context,
              EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
              core::time::MonotonicClock *monotonic_clock = nullptr,
              SnapshotParticipantRegistry participant_registry = {});

    [[nodiscard]] PersistenceStatus
    try_load(const std::filesystem::path &path, std::shared_ptr<const Gy09WorldContext> context,
             EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
             core::time::MonotonicClock *monotonic_clock = nullptr,
             SnapshotParticipantRegistry participant_registry = {}) noexcept;

  private:
    std::unique_ptr<Gy09WorldSession> active_;
};

} // namespace eldoria::simulation::persistence
