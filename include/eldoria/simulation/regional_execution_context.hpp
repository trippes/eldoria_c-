#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/simulation/gy09_world_context.hpp"
#include "eldoria/simulation/world_calendar.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace eldoria::simulation
{

/// Immutable, LocalArea-scoped execution inputs. It deliberately exposes no
/// WorldClock, SimulationRuntime, or global SimulationPipeline handle.
struct RegionalExecutionRequest final
{
    world::WorldId world{};
    world::LocalAreaId local_area{};
    std::uint64_t target_world_tick{0};
    std::uint64_t completed_world_day{0};
    WorldSeason season{WorldSeason::spring};
    std::uint32_t policy_version{1};
};

class RegionalExecutionContext final
{
  public:
    [[nodiscard]] static core::Result<RegionalExecutionContext>
    create(
        std::shared_ptr<const Gy09WorldContext> world_context,
        RegionalExecutionRequest request)
    {
        if (!world_context || !request.world || !request.local_area ||
            request.policy_version == 0 || request.world != world_context->world_id() ||
            request.season > WorldSeason::winter)
        {
            return core::Result<RegionalExecutionContext>::failure(
                {core::ErrorCode::invalid_argument,
                 "Regional execution request has invalid or mismatched identity/policy"});
        }

        RegionalExecutionContext result{std::move(world_context), request};
        const auto &entries = result.world_context_->association()->entries;
        for (const auto &entry : entries)
        {
            if (entry.disposition == MacroSampleDisposition::owned &&
                entry.owner == request.local_area)
            {
                result.owned_sample_indices_.push_back(entry.key.sample_index);
            }
        }

        std::sort(result.owned_sample_indices_.begin(), result.owned_sample_indices_.end());

        if (result.owned_sample_indices_.empty())
        {
            return core::Result<RegionalExecutionContext>::failure(
                {core::ErrorCode::out_of_range,
                 "LocalArea has no MacroSample ownership in this world"});
        }

        return core::Result<RegionalExecutionContext>::success(std::move(result));
    }

    [[nodiscard]] world::WorldId world_id() const noexcept
    {
        return request_.world;
    }
    [[nodiscard]] world::LocalAreaId local_area_id() const noexcept
    {
        return request_.local_area;
    }
    [[nodiscard]] std::uint64_t target_world_tick() const noexcept
    {
        return request_.target_world_tick;
    }
    [[nodiscard]] std::uint64_t completed_world_day() const noexcept
    {
        return request_.completed_world_day;
    }
    [[nodiscard]] WorldSeason season() const noexcept
    {
        return request_.season;
    }
    [[nodiscard]] std::uint32_t policy_version() const noexcept
    {
        return request_.policy_version;
    }
    [[nodiscard]] std::span<const std::uint64_t> owned_sample_indices() const noexcept
    {
        return owned_sample_indices_;
    }

    [[nodiscard]] bool can_write_sample(std::uint64_t sample_index) const noexcept
    {
        return std::binary_search(owned_sample_indices_.begin(), owned_sample_indices_.end(),
                                  sample_index);
    }

    [[nodiscard]] core::Result<void>
    validate_write_set(std::span<const std::uint64_t> sample_indices) const
    {
        std::vector<std::uint64_t> canonical{sample_indices.begin(), sample_indices.end()};
        std::sort(canonical.begin(), canonical.end());
        if (std::adjacent_find(canonical.begin(), canonical.end()) != canonical.end())
        {
            return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                                                 "Regional write set contains duplicate samples"});
        }
        for (const auto index : canonical)
        {
            if (!can_write_sample(index))
            {
                return core::Result<void>::failure(
                    {core::ErrorCode::out_of_range,
                     "Regional write set attempts to mutate a sample owned by another LocalArea"});
            }
        }
        return core::Result<void>::success();
    }

  private:
    RegionalExecutionContext(std::shared_ptr<const Gy09WorldContext> world_context,
                             RegionalExecutionRequest request)
        : world_context_{std::move(world_context)}, request_{request}
    {
    }

    std::shared_ptr<const Gy09WorldContext> world_context_;
    RegionalExecutionRequest request_{};
    std::vector<std::uint64_t> owned_sample_indices_;
};

} // namespace eldoria::simulation
