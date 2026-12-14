#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/world/geography_records.hpp"

#include <algorithm>
#include <compare>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace eldoria::simulation
{

enum class RegionalLifecycleState : std::uint8_t
{
    active,
    remote,
    catching_up
};
enum class SimulationLod : std::uint8_t
{
    high,
    medium,
    low
};
enum class RegionalExecutionCapability : std::uint8_t
{
    exact_sequential,
    exact_batched,
    bounded_approximation,
    deferred_exact_catch_up
};

struct RegionalLifecycleRecord final
{
    world::WorldId world{};
    world::LocalAreaId local_area{};
    RegionalLifecycleState state{RegionalLifecycleState::active};
    SimulationLod lod{SimulationLod::high};
    std::uint64_t last_committed_world_tick{0};
    std::uint64_t last_committed_world_day{0};
    std::uint64_t catch_up_target_tick{0};
    std::uint64_t next_catch_up_tick{0};
    std::uint32_t schema_version{1};
    std::uint32_t policy_version{1};
    [[nodiscard]] friend bool operator==(const RegionalLifecycleRecord &,
                                         const RegionalLifecycleRecord &) = default;
};

struct RegionalSystemCapability final
{
    std::string system_id;
    RegionalExecutionCapability capability{RegionalExecutionCapability::exact_sequential};
    std::uint32_t schema_version{1};
    std::uint32_t policy_version{1};
    std::uint32_t maximum_error_ppm{0};
    bool canonical_parity_verified{false};
    bool invariant_contract_verified{false};
};

struct RegionalActivationRequest final
{
    world::WorldId world{};
    world::LocalAreaId local_area{};
    bool critical_event_pending{false};
    bool direct_interaction{false};
    bool dependency_required{false};
    bool accuracy_required{false};
    std::uint64_t last_committed_world_tick{0};
};

struct RegionalActivationPriority final
{
    std::uint8_t priority_class{3};
    std::uint64_t last_committed_world_tick{0};
    std::uint64_t world_id{0};
    std::uint64_t local_area_id{0};
    [[nodiscard]] friend constexpr auto
    operator<=>(const RegionalActivationPriority &,
                const RegionalActivationPriority &) noexcept = default;
};

[[nodiscard]] inline core::Result<void>
validate_regional_lifecycle(const RegionalLifecycleRecord &record)
{
    if (!record.world || !record.local_area || record.schema_version == 0 ||
        record.policy_version == 0)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Regional lifecycle identity and versions must be non-zero"});

    switch (record.lod)
    {
    case SimulationLod::high:
    case SimulationLod::medium:
    case SimulationLod::low:
        break;
    default:
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Unknown simulation LOD"});
    }

    switch (record.state)
    {
    case RegionalLifecycleState::active:
        if (record.lod == SimulationLod::low || record.catch_up_target_tick != 0 ||
            record.next_catch_up_tick != 0)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Active region cannot use LOD-L or retain catch-up continuation"});
        break;
    case RegionalLifecycleState::remote:
        if (record.lod != SimulationLod::low || record.catch_up_target_tick != 0 ||
            record.next_catch_up_tick != 0)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Remote region must use LOD-L and have no active catch-up continuation"});
        break;
    case RegionalLifecycleState::catching_up:
        if (record.lod != SimulationLod::low ||
            record.last_committed_world_tick == std::numeric_limits<std::uint64_t>::max() ||
            record.catch_up_target_tick <= record.last_committed_world_tick ||
            record.next_catch_up_tick != record.last_committed_world_tick + 1 ||
            record.next_catch_up_tick > record.catch_up_target_tick)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "CatchingUp region has an invalid LOD or continuation interval"});
        break;
    default:
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Unknown regional lifecycle state"});
    }
    return core::Result<void>::success();
}

[[nodiscard]] inline core::Result<void>
validate_regional_capability(const RegionalSystemCapability &capability)
{
    if (capability.system_id.empty() || capability.schema_version == 0 ||
        capability.policy_version == 0)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Regional system capability requires an ID and non-zero versions"});

    for (const unsigned char value : capability.system_id)
    {
        const bool valid = (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
                           (value >= '0' && value <= '9') || value == '.' || value == '_' ||
                           value == '-';
        if (!valid)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument,
                 "Regional system ID must be a stable ASCII identifier"});
    }

    switch (capability.capability)
    {
    case RegionalExecutionCapability::exact_sequential:
    case RegionalExecutionCapability::deferred_exact_catch_up:
        if (capability.maximum_error_ppm != 0)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument,
                 "Exact capability cannot declare an approximation error bound"});
        break;
    case RegionalExecutionCapability::exact_batched:
        if (!capability.canonical_parity_verified || capability.maximum_error_ppm != 0)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "ExactBatched requires canonical parity evidence and zero approximation error"});
        break;
    case RegionalExecutionCapability::bounded_approximation:
        if (capability.maximum_error_ppm == 0 || !capability.invariant_contract_verified)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "BoundedApproximation requires a non-zero error bound and verified invariants"});
        break;
    default:
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Unknown regional execution capability"});
    }
    return core::Result<void>::success();
}

[[nodiscard]] inline RegionalActivationPriority
activation_priority(const RegionalActivationRequest &request) noexcept
{
    const std::uint8_t priority_class = request.critical_event_pending ? 0
                                        : request.direct_interaction   ? 1
                                        : (request.dependency_required || request.accuracy_required)
                                            ? 2
                                            : 3;
    return {priority_class, request.last_committed_world_tick, request.world.value,
            request.local_area.value};
}

[[nodiscard]] inline core::Result<void>
transition_region_to_remote(RegionalLifecycleRecord &record, std::uint64_t committed_world_tick,
                            std::uint64_t committed_world_day, bool transaction_open)
{
    const auto valid = validate_regional_lifecycle(record);
    if (!valid)
        return valid;
    if (record.state != RegionalLifecycleState::active || transaction_open ||
        committed_world_tick < record.last_committed_world_tick ||
        committed_world_day < record.last_committed_world_day)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Remote transition requires an idle Active region and monotonic committed time"});

    auto candidate = record;
    candidate.state = RegionalLifecycleState::remote;
    candidate.lod = SimulationLod::low;
    candidate.last_committed_world_tick = committed_world_tick;
    candidate.last_committed_world_day = committed_world_day;
    const auto candidate_valid = validate_regional_lifecycle(candidate);
    if (!candidate_valid)
        return candidate_valid;
    record = candidate;
    return core::Result<void>::success();
}

[[nodiscard]] inline core::Result<void> begin_regional_catch_up(RegionalLifecycleRecord &record,
                                                                std::uint64_t target_world_tick)
{
    const auto valid = validate_regional_lifecycle(record);
    if (!valid)
        return valid;
    if (record.state != RegionalLifecycleState::remote ||
        target_world_tick < record.last_committed_world_tick)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Catch-up requires a Remote region and a non-regressing target tick"});

    auto candidate = record;
    if (target_world_tick == candidate.last_committed_world_tick)
    {
        candidate.state = RegionalLifecycleState::active;
        candidate.lod = SimulationLod::high;
    }
    else
    {
        if (candidate.last_committed_world_tick == std::numeric_limits<std::uint64_t>::max())
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Regional catch-up cursor overflow"});
        candidate.state = RegionalLifecycleState::catching_up;
        candidate.catch_up_target_tick = target_world_tick;
        candidate.next_catch_up_tick = candidate.last_committed_world_tick + 1;
    }
    const auto candidate_valid = validate_regional_lifecycle(candidate);
    if (!candidate_valid)
        return candidate_valid;
    record = candidate;
    return core::Result<void>::success();
}

[[nodiscard]] inline core::Result<void>
commit_regional_catch_up_batch(RegionalLifecycleRecord &record, std::uint64_t expected_first_tick,
                               std::uint64_t committed_through_tick)
{
    return commit_regional_catch_up_batch(record, expected_first_tick, committed_through_tick,
                                          record.last_committed_world_day);
}

[[nodiscard]] inline core::Result<void>
commit_regional_catch_up_batch(RegionalLifecycleRecord &record, std::uint64_t expected_first_tick,
                               std::uint64_t committed_through_tick,
                               std::uint64_t completed_world_day)
{
    const auto valid = validate_regional_lifecycle(record);
    if (!valid)
        return valid;
    if (record.state != RegionalLifecycleState::catching_up ||
        expected_first_tick != record.next_catch_up_tick ||
        committed_through_tick < expected_first_tick ||
        committed_through_tick > record.catch_up_target_tick ||
        completed_world_day < record.last_committed_world_day)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Catch-up batch does not match the persisted continuation interval"});

    auto candidate = record;
    candidate.last_committed_world_tick = committed_through_tick;
    candidate.last_committed_world_day = completed_world_day;
    if (committed_through_tick == candidate.catch_up_target_tick)
    {
        candidate.state = RegionalLifecycleState::active;
        candidate.lod = SimulationLod::high;
        candidate.catch_up_target_tick = 0;
        candidate.next_catch_up_tick = 0;
    }
    else
    {
        if (committed_through_tick == std::numeric_limits<std::uint64_t>::max())
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Regional catch-up continuation overflow"});
        candidate.next_catch_up_tick = committed_through_tick + 1;
    }
    const auto candidate_valid = validate_regional_lifecycle(candidate);
    if (!candidate_valid)
        return candidate_valid;
    record = candidate;
    return core::Result<void>::success();
}

/// Owns the canonical lifecycle record set for one world. Mutations are
/// applied to a candidate record and published only after invariant checks.
class RegionalLifecycleManager final
{
  public:
    [[nodiscard]] static core::Result<RegionalLifecycleManager>
    create(world::WorldId world_id, std::vector<RegionalLifecycleRecord> records)
    {
        if (!world_id)
        {
            return core::Result<RegionalLifecycleManager>::failure(
                {core::ErrorCode::invalid_argument, "Lifecycle manager requires a valid WorldId"});
        }

        std::sort(records.begin(), records.end(), [](const auto &left, const auto &right)
                  { return left.local_area.value < right.local_area.value; });
        for (std::size_t index = 0; index < records.size(); ++index)
        {
            const auto &record = records[index];
            if (record.world != world_id)
            {
                return core::Result<RegionalLifecycleManager>::failure(
                    {core::ErrorCode::invalid_argument,
                     "Lifecycle record belongs to another world"});
            }
            const auto valid = validate_regional_lifecycle(record);
            if (!valid)
            {
                return core::Result<RegionalLifecycleManager>::failure(valid.error());
            }
            if (index != 0 && records[index - 1].local_area == record.local_area)
            {
                return core::Result<RegionalLifecycleManager>::failure(
                    {core::ErrorCode::invalid_argument, "Duplicate LocalArea lifecycle record"});
            }
        }

        return core::Result<RegionalLifecycleManager>::success(
            RegionalLifecycleManager{world_id, std::move(records)});
    }

    [[nodiscard]] world::WorldId world_id() const noexcept
    {
        return world_id_;
    }

    void swap(RegionalLifecycleManager &other) noexcept
    {
        std::swap(world_id_, other.world_id_);
        records_.swap(other.records_);
    }

    [[nodiscard]] const std::vector<RegionalLifecycleRecord> &records() const noexcept
    {
        return records_;
    }

    [[nodiscard]] const RegionalLifecycleRecord *find(world::LocalAreaId local_area) const noexcept
    {
        const auto iterator = std::lower_bound(records_.cbegin(), records_.cend(), local_area.value,
                                               [](const auto &record, std::uint64_t value)
                                               { return record.local_area.value < value; });
        return iterator == records_.cend() ? nullptr : &*iterator;
    }

    [[nodiscard]] core::Result<void> transition_to_remote(world::LocalAreaId local_area,
                                                          std::uint64_t committed_world_tick,
                                                          std::uint64_t committed_world_day,
                                                          bool transaction_open)
    {
        auto iterator = locate(local_area);
        if (iterator == records_.end())
        {
            return missing_region();
        }
        auto candidate = *iterator;
        const auto result = eldoria::simulation::transition_region_to_remote(
            candidate, committed_world_tick, committed_world_day, transaction_open);
        if (!result)
        {
            return result;
        }
        *iterator = std::move(candidate);
        return core::Result<void>::success();
    }

    [[nodiscard]] core::Result<void> begin_catch_up(world::LocalAreaId local_area,
                                                    std::uint64_t target_world_tick)
    {
        auto iterator = locate(local_area);
        if (iterator == records_.end())
        {
            return missing_region();
        }
        auto candidate = *iterator;
        const auto result = begin_regional_catch_up(candidate, target_world_tick);
        if (!result)
        {
            return result;
        }
        *iterator = std::move(candidate);
        return core::Result<void>::success();
    }

    [[nodiscard]] core::Result<void> commit_catch_up_batch(world::LocalAreaId local_area,
                                                           std::uint64_t expected_first_tick,
                                                           std::uint64_t committed_through_tick)
    {
        const auto *record = find(local_area);
        if (record == nullptr)
        {
            return missing_region();
        }
        return commit_catch_up_batch(local_area, expected_first_tick, committed_through_tick,
                                     record->last_committed_world_day);
    }

    [[nodiscard]] core::Result<void> commit_catch_up_batch(world::LocalAreaId local_area,
                                                           std::uint64_t expected_first_tick,
                                                           std::uint64_t committed_through_tick,
                                                           std::uint64_t completed_world_day)
    {
        auto iterator = locate(local_area);
        if (iterator == records_.end())
        {
            return missing_region();
        }
        auto candidate = *iterator;
        const auto result = eldoria::simulation::commit_regional_catch_up_batch(
            candidate, expected_first_tick, committed_through_tick, completed_world_day);
        if (!result)
        {
            return result;
        }
        *iterator = std::move(candidate);
        return core::Result<void>::success();
    }

    [[nodiscard]] std::uint64_t canonical_hash() const noexcept
    {
        auto hash = std::uint64_t{14695981039346656037ULL};
        const auto append = [&hash](std::uint64_t value, std::size_t width) noexcept
        {
            for (std::size_t index = 0; index < width; ++index)
            {
                hash ^= static_cast<std::uint8_t>(value >> (index * 8U));
                hash *= 1099511628211ULL;
            }
        };
        append(1, sizeof(std::uint32_t));
        append(world_id_.value, sizeof(world_id_.value));
        append(records_.size(), sizeof(std::uint64_t));
        for (const auto &record : records_)
        {
            append(record.world.value, sizeof(record.world.value));
            append(record.local_area.value, sizeof(record.local_area.value));
            append(static_cast<std::uint8_t>(record.state), sizeof(std::uint8_t));
            append(static_cast<std::uint8_t>(record.lod), sizeof(std::uint8_t));
            append(record.last_committed_world_tick, sizeof(record.last_committed_world_tick));
            append(record.last_committed_world_day, sizeof(record.last_committed_world_day));
            append(record.catch_up_target_tick, sizeof(record.catch_up_target_tick));
            append(record.next_catch_up_tick, sizeof(record.next_catch_up_tick));
            append(record.schema_version, sizeof(record.schema_version));
            append(record.policy_version, sizeof(record.policy_version));
        }
        return hash;
    }

  private:
    using Iterator = std::vector<RegionalLifecycleRecord>::iterator;

    RegionalLifecycleManager(world::WorldId world_id, std::vector<RegionalLifecycleRecord> records)
        : world_id_{world_id}, records_{std::move(records)}
    {
    }

    [[nodiscard]] Iterator locate(world::LocalAreaId local_area) noexcept
    {
        return std::lower_bound(records_.begin(), records_.end(), local_area.value,
                                [](const auto &record, std::uint64_t value)
                                { return record.local_area.value < value; });
    }

    [[nodiscard]] core::Result<void> missing_region() const
    {
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range, "LocalArea has no lifecycle record in this world"});
    }

    world::WorldId world_id_{};
    std::vector<RegionalLifecycleRecord> records_;
};

} // namespace eldoria::simulation
