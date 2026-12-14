#pragma once

#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/world/geography_records.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace eldoria::simulation
{

struct MacroSampleKey final
{
    world::WorldId world{};
    std::uint64_t sample_index{0};

    friend bool operator==(const MacroSampleKey&, const MacroSampleKey&) = default;
};

/// Repeats the real geographic ancestor records so the builder can validate
/// the complete World -> Continent -> GeographicRegion -> LocalArea chain.
struct LocalAreaWorldLink final
{
    world::WorldId world{};
    world::ContinentRecord continent{};
    world::GeographicRegionRecord region{};
    world::LocalAreaRecord local_area{};
};

struct MacroSampleExclusion final
{
    std::uint64_t sample_index{0};
    std::string reason_code;
};

enum class MacroSampleDisposition : std::uint8_t
{
    owned = 1,
    excluded = 2
};

struct MacroSampleAssociation final
{
    MacroSampleKey key{};
    MacroSampleDisposition disposition{MacroSampleDisposition::owned};
    world::LocalAreaId owner{};
    std::string exclusion_reason;
};

struct LocalAreaMacroAssociation final
{
    std::uint32_t schema_version{1};
    world::WorldId world{};
    std::vector<MacroSampleAssociation> entries;
    std::uint64_t canonical_hash{0};
};

namespace association_detail
{

inline constexpr std::uint64_t offset = 14695981039346656037ULL;
inline constexpr std::uint64_t prime = 1099511628211ULL;

inline void byte(std::uint64_t& hash, std::uint8_t value) noexcept
{
    hash ^= value;
    hash *= prime;
}

template <class T>
inline void le(std::uint64_t& hash, T value) noexcept
{
    using Unsigned = std::make_unsigned_t<T>;
    const auto encoded = static_cast<Unsigned>(value);
    for (std::size_t i = 0; i < sizeof(T); ++i)
    {
        byte(hash, static_cast<std::uint8_t>(encoded >> (8U * i)));
    }
}

inline void str(std::uint64_t& hash, std::string_view value) noexcept
{
    le(hash, static_cast<std::uint64_t>(value.size()));
    for (const unsigned char character : value)
    {
        byte(hash, character);
    }
}

inline std::uint64_t hash(
    const LocalAreaMacroAssociation& association,
    const generation::MacroGeography& geography) noexcept
{
    auto result = offset;
    le(result, association.schema_version);
    le(result, association.world.value);
    le(result, geography.seed);
    le(result, geography.schema_version);
    le(result, geography.generation_configuration_schema_version);
    le(result, geography.macro_configuration_schema_version);
    le(result, geography.columns);
    le(result, geography.rows);
    le(result, geography.world_bounds.min.x);
    le(result, geography.world_bounds.min.y);
    le(result, geography.world_bounds.max.x);
    le(result, geography.world_bounds.max.y);
    le(result, static_cast<std::uint64_t>(association.entries.size()));

    for (const auto& entry : association.entries)
    {
        le(result, entry.key.world.value);
        le(result, entry.key.sample_index);
        byte(result, static_cast<std::uint8_t>(entry.disposition));
        le(result, entry.owner.value);
        str(result, entry.exclusion_reason);
    }
    return result;
}

inline bool same_bounds(
    const world::GridBounds& left,
    const world::GridBounds& right) noexcept
{
    return left.min.x == right.min.x && left.min.y == right.min.y
        && left.max.x == right.max.x && left.max.y == right.max.y;
}

} // namespace association_detail

[[nodiscard]] inline core::Result<LocalAreaMacroAssociation>
build_local_area_macro_association(
    const world::WorldDefinition& geo_world,
    const generation::MacroGeography& geography,
    std::vector<LocalAreaWorldLink> areas,
    std::vector<MacroSampleExclusion> exclusions = {})
{
    using namespace association_detail;

    const auto world_validation = world::validate_world_definition(geo_world);
    if (!world_validation)
    {
        return core::Result<LocalAreaMacroAssociation>::failure(
            world_validation.error());
    }

    const auto geography_validation = geography.validate();
    if (!geography_validation)
    {
        return core::Result<LocalAreaMacroAssociation>::failure(
            geography_validation.error());
    }

    const auto& bounds = geography.world_bounds;
    if (geography.world_id != geo_world.id
        || !same_bounds(bounds, geo_world.bounds))
    {
        return core::Result<LocalAreaMacroAssociation>::failure({
            core::ErrorCode::invalid_argument,
            "MacroGeography/geographic WorldDefinition mismatch"});
    }

    std::sort(
        areas.begin(),
        areas.end(),
        [](const auto& left, const auto& right)
        {
            return left.local_area.id.value < right.local_area.id.value;
        });

    for (std::size_t i = 0; i < areas.size(); ++i)
    {
        const auto& area = areas[i];
        if (area.world != geo_world.id)
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::invalid_argument,
                "LocalArea ancestor chain belongs to a different world"});
        }

        const auto continent_validation = world::validate_child_record(
            geo_world.id, geo_world.bounds, area.continent);
        if (!continent_validation)
        {
            return core::Result<LocalAreaMacroAssociation>::failure(
                continent_validation.error());
        }

        const auto region_validation = world::validate_child_record(
            area.continent.id, area.continent.bounds, area.region);
        if (!region_validation)
        {
            return core::Result<LocalAreaMacroAssociation>::failure(
                region_validation.error());
        }

        const auto local_area_validation = world::validate_child_record(
            area.region.id, area.region.bounds, area.local_area);
        if (!local_area_validation)
        {
            return core::Result<LocalAreaMacroAssociation>::failure(
                local_area_validation.error());
        }

        if (!geo_world.bounds.contains_bounds(area.local_area.bounds))
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::out_of_range,
                "LocalArea bounds are outside the geographic world"});
        }

        if (i > 0 && areas[i - 1].local_area.id == area.local_area.id)
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::invalid_state, "Duplicate LocalAreaId"});
        }

        for (std::size_t j = 0; j < i; ++j)
        {
            const auto& previous = areas[j];

            if (previous.continent.id == area.continent.id
                && (previous.continent.parent_id != area.continent.parent_id
                    || !same_bounds(
                        previous.continent.bounds, area.continent.bounds)))
            {
                return core::Result<LocalAreaMacroAssociation>::failure({
                    core::ErrorCode::invalid_state,
                    "Conflicting Continent ancestor records"});
            }

            if (previous.region.id == area.region.id
                && (previous.region.parent_id != area.region.parent_id
                    || !same_bounds(previous.region.bounds, area.region.bounds)))
            {
                return core::Result<LocalAreaMacroAssociation>::failure({
                    core::ErrorCode::invalid_state,
                    "Conflicting GeographicRegion ancestor records"});
            }

            if (area.local_area.bounds.overlaps(previous.local_area.bounds))
            {
                return core::Result<LocalAreaMacroAssociation>::failure({
                    core::ErrorCode::invalid_state,
                    "Overlapping LocalArea ownership bounds"});
            }
        }
    }

    const auto sample_count =
        static_cast<std::uint64_t>(geography.columns) * geography.rows;
    if (sample_count == 0 || sample_count != geography.samples.size())
    {
        return core::Result<LocalAreaMacroAssociation>::failure({
            core::ErrorCode::invalid_state,
            "Macro sample dimensions/count mismatch"});
    }

    std::sort(
        exclusions.begin(),
        exclusions.end(),
        [](const auto& left, const auto& right)
        {
            return left.sample_index < right.sample_index;
        });

    for (std::size_t i = 0; i < exclusions.size(); ++i)
    {
        if (exclusions[i].sample_index >= sample_count
            || exclusions[i].reason_code.empty()
            || (i > 0
                && exclusions[i - 1].sample_index == exclusions[i].sample_index))
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::invalid_argument,
                "Invalid/duplicate explicit exclusion"});
        }
    }

    LocalAreaMacroAssociation result;
    result.world = geo_world.id;
    result.entries.reserve(static_cast<std::size_t>(sample_count));
    std::size_t exclusion_index = 0;

    for (std::uint64_t index = 0; index < sample_count; ++index)
    {
        const auto sample = geography.sample_bounds(
            static_cast<std::uint32_t>(index % geography.columns),
            static_cast<std::uint32_t>(index / geography.columns));
        if (!sample)
        {
            return core::Result<LocalAreaMacroAssociation>::failure(
                sample.error());
        }

        const MacroSampleExclusion* exclusion = nullptr;
        if (exclusion_index < exclusions.size()
            && exclusions[exclusion_index].sample_index == index)
        {
            exclusion = &exclusions[exclusion_index++];
        }

        std::vector<world::LocalAreaId> owners;
        bool partial_overlap = false;
        for (const auto& area : areas)
        {
            if (area.local_area.bounds.contains_bounds(sample.value()))
            {
                owners.push_back(area.local_area.id);
            }
            else if (area.local_area.bounds.overlaps(sample.value()))
            {
                partial_overlap = true;
            }
        }

        if (exclusion != nullptr)
        {
            if (!owners.empty() || partial_overlap)
            {
                return core::Result<LocalAreaMacroAssociation>::failure({
                    core::ErrorCode::invalid_state,
                    "Exclusion conflicts with LocalArea coverage"});
            }

            result.entries.push_back({
                {geo_world.id, index},
                MacroSampleDisposition::excluded,
                {},
                exclusion->reason_code});
            continue;
        }

        if (partial_overlap)
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::invalid_state,
                "Macro sample straddles LocalArea boundary"});
        }

        if (owners.empty())
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::out_of_range,
                "Unmapped sample requires explicit exclusion"});
        }

        if (owners.size() != 1)
        {
            return core::Result<LocalAreaMacroAssociation>::failure({
                core::ErrorCode::invalid_state,
                "Duplicate sample ownership"});
        }

        result.entries.push_back({
            {geo_world.id, index},
            MacroSampleDisposition::owned,
            owners.front(),
            {}});
    }

    result.canonical_hash = hash(result, geography);
    return core::Result<LocalAreaMacroAssociation>::success(
        std::move(result));
}

} // namespace eldoria::simulation
