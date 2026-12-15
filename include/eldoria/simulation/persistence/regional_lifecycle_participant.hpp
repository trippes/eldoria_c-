#pragma once
#include "eldoria/simulation/persistence/snapshot_participant.hpp"
#include "eldoria/simulation/regional_lifecycle.hpp"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
namespace eldoria::simulation::persistence
{
class RegionalLifecycleSnapshotParticipant final : public SnapshotParticipant
{
  public:
    static constexpr std::string_view id{"eldoria.gy09.lifecycle"};
    static constexpr std::uint32_t participant_schema = 1;
    explicit RegionalLifecycleSnapshotParticipant(RegionalLifecycleManager manager)
        : manager_{std::move(manager)}
    {
    }
    [[nodiscard]] std::string_view participant_id() const noexcept override
    {
        return id;
    }
    [[nodiscard]] std::uint32_t schema_version() const noexcept override
    {
        return participant_schema;
    }
    [[nodiscard]] RegionalLifecycleManager &manager() noexcept
    {
        return manager_;
    }
    [[nodiscard]] const RegionalLifecycleManager &manager() const noexcept
    {
        return manager_;
    }
    [[nodiscard]] std::vector<std::byte> capture_state() const override
    {
        std::vector<std::byte> out;
        const auto u8 = [&](std::uint8_t v) { out.push_back(static_cast<std::byte>(v)); };
        const auto u32 = [&](std::uint32_t v)
        {
            for (unsigned i = 0; i < 4; ++i)
                u8(static_cast<std::uint8_t>(v >> (i * 8U)));
        };
        const auto u64 = [&](std::uint64_t v)
        {
            for (unsigned i = 0; i < 8; ++i)
                u8(static_cast<std::uint8_t>(v >> (i * 8U)));
        };
        for (char c : std::string_view{"E9LC"})
            u8(static_cast<std::uint8_t>(c));
        u32(participant_schema);
        u64(manager_.world_id().value);
        u64(manager_.records().size());
        for (const auto &r : manager_.records())
        {
            u64(r.world.value);
            u64(r.local_area.value);
            u8(static_cast<std::uint8_t>(r.state));
            u8(static_cast<std::uint8_t>(r.lod));
            u64(r.last_committed_world_tick);
            u64(r.last_committed_world_day);
            u64(r.catch_up_target_tick);
            u64(r.next_catch_up_tick);
            u32(r.schema_version);
            u32(r.policy_version);
        }
        return out;
    }
    [[nodiscard]] static RegionalLifecycleManager deserialize(std::span<const std::byte> bytes)
    {
        std::size_t pos = 0;
        const auto require = [&](std::size_t n)
        {
            if (pos > bytes.size() || n > bytes.size() - pos)
                throw std::invalid_argument("Truncated lifecycle snapshot");
        };
        const auto u8 = [&]()
        {
            require(1);
            return std::to_integer<std::uint8_t>(bytes[pos++]);
        };
        const auto u32 = [&]()
        {
            std::uint32_t v = 0;
            for (unsigned i = 0; i < 4; ++i)
                v |= static_cast<std::uint32_t>(u8()) << (i * 8U);
            return v;
        };
        const auto u64 = [&]()
        {
            std::uint64_t v = 0;
            for (unsigned i = 0; i < 8; ++i)
                v |= static_cast<std::uint64_t>(u8()) << (i * 8U);
            return v;
        };
        for (char c : std::string_view{"E9LC"})
            if (u8() != static_cast<std::uint8_t>(c))
                throw std::invalid_argument("Invalid lifecycle snapshot magic");
        if (u32() != participant_schema)
            throw std::invalid_argument("Unsupported lifecycle snapshot schema");
        const world::WorldId world_id{u64()};
        const auto count = u64();
        if (!world_id || count > 65536U)
            throw std::invalid_argument("Invalid lifecycle snapshot identity/count");
        std::vector<RegionalLifecycleRecord> records;
        records.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i)
        {
            RegionalLifecycleRecord r;
            r.world = world::WorldId{u64()};
            r.local_area = world::LocalAreaId{u64()};
            r.state = static_cast<RegionalLifecycleState>(u8());
            r.lod = static_cast<SimulationLod>(u8());
            r.last_committed_world_tick = u64();
            r.last_committed_world_day = u64();
            r.catch_up_target_tick = u64();
            r.next_catch_up_tick = u64();
            r.schema_version = u32();
            r.policy_version = u32();
            records.push_back(r);
        }
        if (pos != bytes.size())
            throw std::invalid_argument("Trailing lifecycle snapshot bytes");
        auto result = RegionalLifecycleManager::create(world_id, std::move(records));
        if (!result)
            throw std::invalid_argument(result.error().message);
        return std::move(result.value());
    }

  private:
    RegionalLifecycleManager manager_;
};
inline void register_regional_lifecycle_factory(SnapshotParticipantRegistry &registry)
{
    registry.register_factory(
        std::string{RegionalLifecycleSnapshotParticipant::id},
        [](std::uint32_t schema,
           std::span<const std::byte> bytes) -> std::unique_ptr<SnapshotParticipant>
        {
            if (schema != RegionalLifecycleSnapshotParticipant::participant_schema)
                throw std::invalid_argument("Unsupported lifecycle participant schema");
            return std::make_unique<RegionalLifecycleSnapshotParticipant>(
                RegionalLifecycleSnapshotParticipant::deserialize(bytes));
        });
}
} // namespace eldoria::simulation::persistence
