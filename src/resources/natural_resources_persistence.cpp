#include "eldoria/resources/natural_resources_persistence.hpp"
#include "eldoria/simulation/persistence/save_game.hpp"
#include <algorithm>
#include <cstddef>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
namespace eldoria::resources
{
namespace persistence = ::eldoria::simulation::persistence;
namespace
{
constexpr std::uint32_t manifest_magic = 0x4d535245U, manifest_version = 1U, part_schema = 1U;
using persistence::SnapshotParticipant;
class ResourceParticipant final : public SnapshotParticipant
{
  public:
    ResourceParticipant(std::string id, std::uint32_t schema, std::vector<std::byte> payload)
        : id_(std::move(id)), schema_(schema), payload_(std::move(payload))
    {
    }
    std::string_view participant_id() const noexcept override
    {
        return id_;
    }
    std::uint32_t schema_version() const noexcept override
    {
        return schema_;
    }
    std::vector<std::byte> capture_state() const override
    {
        return payload_;
    }
    const std::vector<std::byte> &payload() const noexcept
    {
        return payload_;
    }

  private:
    std::string id_;
    std::uint32_t schema_;
    std::vector<std::byte> payload_;
};
struct Writer
{
    std::vector<std::byte> v;
    void u8(std::uint8_t x)
    {
        v.push_back(static_cast<std::byte>(x));
    }
    void u32(std::uint32_t x)
    {
        for (unsigned i = 0; i < 4; ++i)
            u8(static_cast<std::uint8_t>(x >> (8U * i)));
    }
    void u64(std::uint64_t x)
    {
        for (unsigned i = 0; i < 8; ++i)
            u8(static_cast<std::uint8_t>(x >> (8U * i)));
    }
};
struct Reader
{
    std::span<const std::byte> v;
    std::size_t p{};
    std::uint8_t u8()
    {
        if (p >= v.size())
            throw std::invalid_argument("Resource manifest truncated");
        return std::to_integer<std::uint8_t>(v[p++]);
    }
    std::uint32_t u32()
    {
        std::uint32_t x = 0;
        for (unsigned i = 0; i < 4; ++i)
            x |= static_cast<std::uint32_t>(u8()) << (8U * i);
        return x;
    }
    std::uint64_t u64()
    {
        std::uint64_t x = 0;
        for (unsigned i = 0; i < 8; ++i)
            x |= static_cast<std::uint64_t>(u8()) << (8U * i);
        return x;
    }
};
std::string chunk_id(std::size_t i)
{
    std::ostringstream s;
    s << "eldoria.resources.v1.chunk." << std::setw(3) << std::setfill('0') << i;
    return s.str();
}
struct Manifest
{
    std::uint64_t total{}, content_hash{}, snapshot_hash{}, metadata_hash{}, catalog_hash{};
    std::uint32_t chunk_bytes{}, chunks{};
};
std::vector<std::byte> encode_manifest(const Manifest &m)
{
    Writer w;
    w.u32(manifest_magic);
    w.u32(manifest_version);
    w.u64(m.total);
    w.u32(m.chunk_bytes);
    w.u32(m.chunks);
    w.u64(m.content_hash);
    w.u64(m.snapshot_hash);
    w.u64(m.metadata_hash);
    w.u64(m.catalog_hash);
    return std::move(w.v);
}
} // namespace
core::Result<std::vector<std::byte>> NaturalResourceWorld::canonical_bytes() const
{
    constexpr std::uint32_t magic = 0x53524745U, format = 3U;
    constexpr std::size_t max_records = 15000000U;
    auto valid = validate();
    if (!valid)
        return core::Result<std::vector<std::byte>>::failure(valid.error());
    if (stocks.size() > max_records || snapshot_hash != calculate_snapshot_hash() ||
        metadata_hash != calculate_metadata_hash())
        return core::Result<std::vector<std::byte>>::failure(
            {core::ErrorCode::out_of_range, "Resource serialization bounds/fingerprint invalid"});
    Writer w;
    w.u32(magic);
    w.u32(format);
    w.u32(schema_version);
    w.u64(world_id);
    w.u64(seed);
    w.u32(columns);
    w.u32(rows);
    w.u32(catalog_schema_version);
    w.u64(catalog_hash);
    w.u32(generator_version);
    w.u32(distribution_config_version);
    w.u32(static_cast<std::uint32_t>(world_profile));
    w.u64(minimum_core_reserve_units);
    w.u64(minimum_progression_reserve_units);
    w.u32(minimum_accessible_deposit_count);
    w.u32(presence_threshold_ppm);
    w.u32(minimum_potential_ppm);
    w.u64(geography_hash);
    w.u64(climate_hash);
    w.u64(last_processed_day);
    w.u64(ledger_sequence);
    w.u64(ledger_chain_hash);
    w.u32(static_cast<std::uint32_t>(stocks.size()));
    for (const auto &s : stocks)
    {
        w.u32(s.sample_index);
        w.u64(s.type.value);
        w.u64(s.amount_units);
        w.u64(s.capacity_units);
        w.u32(s.potential_ppm);
    }
    w.u64(canonical_hash);
    w.u64(snapshot_hash);
    w.u64(metadata_hash);
    if (w.v.size() > 512U * 1024U * 1024U)
        return core::Result<std::vector<std::byte>>::failure(
            {core::ErrorCode::out_of_range, "Resource artifact exceeds save byte limit"});
    return core::Result<std::vector<std::byte>>::success(std::move(w.v));
}
core::Result<NaturalResourceWorld>
NaturalResourceWorld::from_canonical_bytes(std::span<const std::byte> bytes)
{
    constexpr std::uint32_t magic = 0x53524745U, format = 3U;
    constexpr std::size_t max_records = 15000000U;
    try
    {
        if (bytes.size() > 512U * 1024U * 1024U)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::out_of_range, "Resource artifact exceeds byte limit"});
        Reader r{bytes};
        if (r.u32() != magic || r.u32() != format)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::unsupported, "Resource artifact magic/version unsupported"});
        NaturalResourceWorld w{};
        w.schema_version = r.u32();
        w.world_id = r.u64();
        w.seed = r.u64();
        w.columns = r.u32();
        w.rows = r.u32();
        w.catalog_schema_version = r.u32();
        w.catalog_hash = r.u64();
        w.generator_version = r.u32();
        w.distribution_config_version = r.u32();
        w.world_profile = static_cast<ResourceWorldProfile>(r.u32());
        w.minimum_core_reserve_units = r.u64();
        w.minimum_progression_reserve_units = r.u64();
        w.minimum_accessible_deposit_count = r.u32();
        w.presence_threshold_ppm = r.u32();
        w.minimum_potential_ppm = r.u32();
        w.geography_hash = r.u64();
        w.climate_hash = r.u64();
        w.last_processed_day = r.u64();
        w.ledger_sequence = r.u64();
        w.ledger_chain_hash = r.u64();
        auto count = r.u32();
        if (count > max_records)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::out_of_range, "Resource stock count exceeds cap"});
        w.stocks.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
            w.stocks.push_back({r.u32(), ResourceTypeId{r.u64()}, r.u64(), r.u64(), r.u32()});
        w.canonical_hash = r.u64();
        w.snapshot_hash = r.u64();
        w.metadata_hash = r.u64();
        if (r.p != r.v.size())
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_argument, "Resource artifact has trailing bytes"});
        auto valid = w.validate();
        if (!valid)
            return core::Result<NaturalResourceWorld>::failure(valid.error());
        if (w.snapshot_hash != w.calculate_snapshot_hash() ||
            w.metadata_hash != w.calculate_metadata_hash())
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_state, "Resource artifact fingerprint mismatch"});
        return core::Result<NaturalResourceWorld>::success(std::move(w));
    }
    catch (const std::exception &e)
    {
        return core::Result<NaturalResourceWorld>::failure(
            {core::ErrorCode::invalid_argument, e.what()});
    }
}

std::vector<std::unique_ptr<persistence::SnapshotParticipant>>
create_natural_resource_snapshot_participants(const NaturalResourceWorld &w,
                                              std::size_t chunk_bytes)
{
    if (!chunk_bytes || chunk_bytes > persistence::maximum_payload_size)
        throw std::invalid_argument("Resource snapshot chunk size outside payload bound");
    auto bytes = w.canonical_bytes();
    if (!bytes)
        throw std::invalid_argument(bytes.error().message);
    const auto &v = bytes.value();
    const auto count = std::max<std::size_t>(1U, (v.size() + chunk_bytes - 1U) / chunk_bytes);
    if (count > natural_resource_snapshot_max_chunks || v.size() > persistence::maximum_save_size)
        throw std::length_error("Resource snapshot exceeds participant chunk capacity");
    Manifest m{v.size(),
               w.canonical_hash,
               w.snapshot_hash,
               w.metadata_hash,
               w.catalog_hash,
               static_cast<std::uint32_t>(chunk_bytes),
               static_cast<std::uint32_t>(count)};
    std::vector<std::unique_ptr<SnapshotParticipant>> out;
    out.reserve(count + 1U);
    out.push_back(std::make_unique<ResourceParticipant>(
        std::string{natural_resource_snapshot_manifest_id}, part_schema, encode_manifest(m)));
    for (std::size_t i = 0; i < count; ++i)
    {
        auto first = i * chunk_bytes, last = std::min(v.size(), first + chunk_bytes);
        std::vector<std::byte> chunk(v.begin() + static_cast<std::ptrdiff_t>(first),
                                     v.begin() + static_cast<std::ptrdiff_t>(last));
        out.push_back(
            std::make_unique<ResourceParticipant>(chunk_id(i), part_schema, std::move(chunk)));
    }
    return out;
}
void register_natural_resource_snapshot_factories(persistence::SnapshotParticipantRegistry &r)
{
    r.register_factory(
        std::string{natural_resource_snapshot_manifest_id},
        [](std::uint32_t schema, std::span<const std::byte> p)
        {
            if (schema != part_schema || p.size() > persistence::maximum_payload_size)
                throw std::invalid_argument("Resource manifest schema/size invalid");
            return std::unique_ptr<SnapshotParticipant>(std::make_unique<ResourceParticipant>(
                std::string{natural_resource_snapshot_manifest_id}, schema,
                std::vector<std::byte>(p.begin(), p.end())));
        });
    for (std::size_t i = 0; i < natural_resource_snapshot_max_chunks; ++i)
    {
        auto id = chunk_id(i);
        r.register_factory(
            id,
            [id](std::uint32_t schema, std::span<const std::byte> p)
            {
                if (schema != part_schema || p.size() > persistence::maximum_payload_size)
                    throw std::invalid_argument("Resource chunk schema/size invalid");
                return std::unique_ptr<SnapshotParticipant>(std::make_unique<ResourceParticipant>(
                    id, schema, std::vector<std::byte>(p.begin(), p.end())));
            });
    }
}
core::Result<NaturalResourceWorld>
assemble_natural_resource_snapshot(const persistence::RestoredParticipants &restored)
{
    try
    {
        const ResourceParticipant *manifest = nullptr;
        std::map<std::size_t, const ResourceParticipant *> chunks;
        constexpr std::string_view prefix = "eldoria.resources.v1.chunk.";
        for (const auto &p : restored.active)
        {
            auto *q = dynamic_cast<const ResourceParticipant *>(p.get());
            if (!q)
                continue;
            if (q->participant_id() == natural_resource_snapshot_manifest_id)
            {
                if (manifest)
                    return core::Result<NaturalResourceWorld>::failure(
                        {core::ErrorCode::invalid_state, "Duplicate resource manifest"});
                manifest = q;
            }
            else if (q->participant_id().starts_with(prefix))
            {
                auto suffix = q->participant_id().substr(prefix.size());
                if (suffix.size() != 3 || !std::all_of(suffix.begin(), suffix.end(),
                                                       [](char c) { return c >= '0' && c <= '9'; }))
                    return core::Result<NaturalResourceWorld>::failure(
                        {core::ErrorCode::invalid_argument, "Malformed resource chunk id"});
                auto n = static_cast<std::size_t>((suffix[0] - '0') * 100 + (suffix[1] - '0') * 10 +
                                                  (suffix[2] - '0'));
                if (!chunks.emplace(n, q).second)
                    return core::Result<NaturalResourceWorld>::failure(
                        {core::ErrorCode::invalid_state, "Duplicate resource chunk"});
            }
        }
        if (!manifest)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::not_found, "Resource manifest missing"});
        Reader r{manifest->payload()};
        if (r.u32() != manifest_magic || r.u32() != manifest_version)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::unsupported, "Resource manifest magic/version unsupported"});
        Manifest m{};
        m.total = r.u64();
        m.chunk_bytes = r.u32();
        m.chunks = r.u32();
        m.content_hash = r.u64();
        m.snapshot_hash = r.u64();
        m.metadata_hash = r.u64();
        m.catalog_hash = r.u64();
        if (r.p != r.v.size())
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_argument, "Resource manifest trailing bytes"});
        if (!m.total || m.total > persistence::maximum_save_size || !m.chunk_bytes ||
            m.chunk_bytes > persistence::maximum_payload_size || !m.chunks ||
            m.chunks > natural_resource_snapshot_max_chunks ||
            m.chunks != (m.total + m.chunk_bytes - 1U) / m.chunk_bytes || chunks.size() != m.chunks)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_state, "Resource chunk manifest bounds invalid"});
        std::vector<std::byte> data;
        data.reserve(static_cast<std::size_t>(m.total));
        for (std::size_t i = 0; i < m.chunks; ++i)
        {
            auto it = chunks.find(i);
            if (it == chunks.end())
                return core::Result<NaturalResourceWorld>::failure(
                    {core::ErrorCode::not_found, "Resource snapshot chunk missing"});
            auto expected = std::min<std::uint64_t>(
                m.chunk_bytes, m.total - static_cast<std::uint64_t>(i) * m.chunk_bytes);
            if (it->second->schema_version() != part_schema ||
                it->second->payload().size() != expected)
                return core::Result<NaturalResourceWorld>::failure(
                    {core::ErrorCode::invalid_state, "Resource chunk size/schema mismatch"});
            const auto &chunk = it->second->payload();
            data.insert(data.end(), chunk.begin(), chunk.end());
        }
        auto world = NaturalResourceWorld::from_canonical_bytes(data);
        if (!world)
            return world;
        if (world.value().canonical_hash != m.content_hash ||
            world.value().snapshot_hash != m.snapshot_hash ||
            world.value().metadata_hash != m.metadata_hash ||
            world.value().catalog_hash != m.catalog_hash)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_state, "Resource manifest fingerprints mismatch"});
        return world;
    }
    catch (const std::exception &e)
    {
        return core::Result<NaturalResourceWorld>::failure(
            {core::ErrorCode::invalid_argument, e.what()});
    }
}
} // namespace eldoria::resources