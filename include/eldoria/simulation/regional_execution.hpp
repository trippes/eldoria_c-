#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/simulation/regional_execution_context.hpp"
#include "eldoria/simulation/regional_lifecycle.hpp"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
namespace eldoria::simulation
{
enum class RegionalSystemExecutionMode : std::uint8_t
{
    exact_sequential,
    exact_batched,
    bounded_approximation,
    deferred_exact_catch_up
};
struct RegionalLodDecision final
{
    SimulationLod requested_lod{SimulationLod::high};
    bool direct_interaction{false}, critical_event_pending{false}, dependency_required{false},
        accuracy_required{false}, catch_up_backlog_exceeds_budget{false};
    std::uint32_t policy_version{1};
};
[[nodiscard]] inline core::Result<SimulationLod> select_regional_lod(const RegionalLodDecision &d)
{
    if (!d.policy_version)
        return core::Result<SimulationLod>::failure(
            {core::ErrorCode::invalid_argument, "Regional LOD policy version must be non-zero"});
    if (d.requested_lod != SimulationLod::high && d.requested_lod != SimulationLod::medium &&
        d.requested_lod != SimulationLod::low)
        return core::Result<SimulationLod>::failure(
            {core::ErrorCode::invalid_argument, "Unknown requested regional LOD"});
    if (d.critical_event_pending || d.direct_interaction || d.dependency_required ||
        d.accuracy_required)
        return core::Result<SimulationLod>::success(SimulationLod::high);
    return core::Result<SimulationLod>::success(
        d.catch_up_backlog_exceeds_budget ? SimulationLod::low : d.requested_lod);
}
[[nodiscard]] inline core::Result<RegionalSystemExecutionMode>
resolve_regional_execution_mode(const RegionalSystemCapability &c, SimulationLod lod)
{
    auto v = validate_regional_capability(c);
    if (!v)
        return core::Result<RegionalSystemExecutionMode>::failure(v.error());
    switch (lod)
    {
    case SimulationLod::high:
        if (c.capability == RegionalExecutionCapability::exact_sequential)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::exact_sequential);
        break;
    case SimulationLod::medium:
        if (c.capability == RegionalExecutionCapability::exact_sequential)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::exact_sequential);
        if (c.capability == RegionalExecutionCapability::exact_batched &&
            c.canonical_parity_verified)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::exact_batched);
        if (c.capability == RegionalExecutionCapability::bounded_approximation &&
            c.invariant_contract_verified && c.maximum_error_ppm)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::bounded_approximation);
        break;
    case SimulationLod::low:
        if (c.capability == RegionalExecutionCapability::exact_sequential)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::exact_sequential);
        if (c.capability == RegionalExecutionCapability::deferred_exact_catch_up)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::deferred_exact_catch_up);
        if (c.capability == RegionalExecutionCapability::bounded_approximation &&
            c.invariant_contract_verified && c.maximum_error_ppm)
            return core::Result<RegionalSystemExecutionMode>::success(
                RegionalSystemExecutionMode::bounded_approximation);
        break;
    default:
        break;
    }
    return core::Result<RegionalSystemExecutionMode>::failure(
        {core::ErrorCode::invalid_state, "No verified system execution mode for requested LOD"});
}
struct RegionalCatchUpRange final
{
    std::uint64_t first_tick{0}, target_tick{0}, completed_world_day{0};
    WorldSeason season{WorldSeason::spring};
    std::uint32_t policy_version{1};
};
class PreparedRegionalSystemCommit
{
  public:
    virtual ~PreparedRegionalSystemCommit() = default;
    virtual void publish() noexcept = 0;
};
struct RegionalPrepareResult final
{
    std::unique_ptr<PreparedRegionalSystemCommit> prepared;
    std::string message;
    std::vector<std::uint64_t> write_set;

    [[nodiscard]] bool succeeded() const noexcept
    {
        return prepared != nullptr;
    }

    [[nodiscard]] static RegionalPrepareResult
    success(std::unique_ptr<PreparedRegionalSystemCommit> value,
            std::vector<std::uint64_t> writes = {})
    {
        return {std::move(value), {}, std::move(writes)};
    }

    [[nodiscard]] static RegionalPrepareResult failure(std::string reason)
    {
        return {nullptr, std::move(reason), {}};
    }
};
class RegionalSystemAdapter
{
  public:
    virtual ~RegionalSystemAdapter() = default;
    [[nodiscard]] virtual RegionalSystemCapability capability() const = 0;
    [[nodiscard]] virtual RegionalPrepareResult prepare_catch_up(const RegionalExecutionContext &,
                                                                 const RegionalCatchUpRange &,
                                                                 RegionalSystemExecutionMode) = 0;
};
class RegionalSystemAdapterRegistry final
{
  public:
    [[nodiscard]] core::Result<void> register_adapter(std::shared_ptr<RegionalSystemAdapter> a)
    {
        if (!a)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument, "Null regional adapter"});
        auto c = a->capability();
        auto v = validate_regional_capability(c);
        if (!v)
            return v;
        auto [it, ok] = adapters_.emplace(c.system_id, std::move(a));
        static_cast<void>(it);
        if (!ok)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument, "Duplicate regional adapter ID"});
        return core::Result<void>::success();
    }
    [[nodiscard]] const std::map<std::string, std::shared_ptr<RegionalSystemAdapter>, std::less<>> &
    adapters() const noexcept
    {
        return adapters_;
    }

  private:
    std::map<std::string, std::shared_ptr<RegionalSystemAdapter>, std::less<>> adapters_;
};
class RegionalCatchUpCoordinator final
{
  public:
    [[nodiscard]] static core::Result<void>
    prepare_and_commit(RegionalLifecycleManager &life, const RegionalExecutionContext &ctx,
                       const RegionalSystemAdapterRegistry &registry, SimulationLod lod,
                       const RegionalCatchUpRange &range)
    {
        if (ctx.world_id() != life.world_id() || !range.policy_version ||
            range.policy_version != ctx.policy_version() || !range.first_tick ||
            range.target_tick < range.first_tick || range.target_tick > ctx.target_world_tick() ||
            range.completed_world_day > ctx.completed_world_day() ||
            range.season > WorldSeason::winter)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument,
                 "Invalid regional catch-up identity, policy, or fixed target"});
        auto rec = life.find(ctx.local_area_id());
        if (!rec || rec->state != RegionalLifecycleState::catching_up ||
            rec->next_catch_up_tick != range.first_tick ||
            rec->catch_up_target_tick != ctx.target_world_tick() ||
            range.target_tick > rec->catch_up_target_tick ||
            range.completed_world_day < rec->last_committed_world_day)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Lifecycle continuation does not match catch-up range"});
        if (registry.adapters().empty())
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Catch-up requires at least one registered regional system adapter"});
        auto candidate = life;
        auto advanced = candidate.commit_catch_up_batch(
            ctx.local_area_id(), range.first_tick, range.target_tick, range.completed_world_day);
        if (!advanced)
            return advanced;
        std::vector<std::unique_ptr<PreparedRegionalSystemCommit>> staged;
        staged.reserve(registry.adapters().size());
        for (const auto &[id, adapter] : registry.adapters())
        {
            static_cast<void>(id);
            const auto capability = adapter->capability();
            if (capability.policy_version != ctx.policy_version())
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     "Regional adapter policy version does not match the fixed execution context"});
            auto mode = resolve_regional_execution_mode(capability, lod);
            if (!mode)
                return core::Result<void>::failure(mode.error());
            auto result = adapter->prepare_catch_up(ctx, range, mode.value());
            if (!result.succeeded())
                return core::Result<void>::failure(
                    {core::ErrorCode::invalid_state,
                     result.message.empty() ? "Adapter preparation failed" : result.message});
            auto writes_valid = ctx.validate_write_set(result.write_set);
            if (!writes_valid)
                return core::Result<void>::failure(writes_valid.error());
            staged.push_back(std::move(result.prepared));
        }
        for (auto &commit : staged)
            commit->publish();
        life.swap(candidate);
        return core::Result<void>::success();
    }
};
} // namespace eldoria::simulation
