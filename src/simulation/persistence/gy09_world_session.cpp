#include "eldoria/simulation/persistence/gy09_world_session.hpp"

#include <utility>

namespace eldoria::simulation::persistence
{

Gy09WorldSession::Gy09WorldSession(std::unique_ptr<WorldSession> session,
                                   std::shared_ptr<const Gy09WorldContext> context)
    : session_{std::move(session)}, context_{std::move(context)}
{
}

core::Result<std::unique_ptr<Gy09WorldSession>>
Gy09WorldSession::create(std::unique_ptr<WorldSession> session,
                         std::shared_ptr<const Gy09WorldContext> context)
{
    if (!session || !context)
    {
        return core::Result<std::unique_ptr<Gy09WorldSession>>::failure(
            {core::ErrorCode::invalid_argument,
             "GY-09 session composition requires a session and context"});
    }

    if (context->simulation_world().get() != &session->world().definition())
    {
        return core::Result<std::unique_ptr<Gy09WorldSession>>::failure(
            {core::ErrorCode::invalid_argument,
             "GY-09 context uses a different simulation WorldDefinition instance"});
    }

    auto result = std::unique_ptr<Gy09WorldSession>{
        new Gy09WorldSession{std::move(session), std::move(context)}};
    return core::Result<std::unique_ptr<Gy09WorldSession>>::success(std::move(result));
}

} // namespace eldoria::simulation::persistence
