#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/simulation/gy09_world_context.hpp"
#include "eldoria/simulation/persistence/world_session.hpp"

#include <memory>

namespace eldoria::simulation::persistence
{

/// Owns the base WorldSession and its immutable GY-09 composition context as
/// one lifetime unit. The base WorldSession remains unchanged.
class Gy09WorldSession final
{
public:
    [[nodiscard]] static core::Result<std::unique_ptr<Gy09WorldSession>> create(
        std::unique_ptr<WorldSession> session,
        std::shared_ptr<const Gy09WorldContext> context);

    [[nodiscard]] WorldSession& session() noexcept
    {
        return *session_;
    }

    [[nodiscard]] const WorldSession& session() const noexcept
    {
        return *session_;
    }

    [[nodiscard]] const Gy09WorldContext& context() const noexcept
    {
        return *context_;
    }

private:
    Gy09WorldSession(std::unique_ptr<WorldSession> session,
                     std::shared_ptr<const Gy09WorldContext> context);

    std::unique_ptr<WorldSession> session_;
    std::shared_ptr<const Gy09WorldContext> context_;
};

} // namespace eldoria::simulation::persistence
