#include "eldoria/simulation/persistence/ecology_snapshot_participant.hpp"
#include <algorithm>
#include <cstdio>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
namespace eldoria::simulation::persistence
{
namespace
{
constexpr std::uint32_t snapshot_magic = 0x4f434c45U;
constexpr std::uint32_t chunk_magic = 0x434b4345U;
constexpr std::uint32_t snapshot_version = 2U;
constexpr std::uint32_t maximum_u24 = 0x00ffffffU;
constexpr std::size_t maximum_snapshot_bytes =
    ecology_snapshot_chunk_bytes * ecology_snapshot_max_chunks;
class Writer
{
  public:
    void u8(std::uint8_t v)
    {
        data.push_back(static_cast<std::byte>(v));
    }
    void u16(std::uint16_t v)
    {
        u8(static_cast<std::uint8_t>(v));
        u8(static_cast<std::uint8_t>(v >> 8U));
    }
    void u24(std::uint32_t v)
    {
        if (v > maximum_u24)
            throw std::out_of_range("Ecology 24-bit field overflow");
        for (unsigned i = 0; i < 3U; ++i)
            u8(static_cast<std::uint8_t>(v >> (8U * i)));
    }
    void u32(std::uint32_t v)
    {
        for (unsigned i = 0; i < 4U; ++i)
            u8(static_cast<std::uint8_t>(v >> (8U * i)));
    }
    void u64(std::uint64_t v)
    {
        for (unsigned i = 0; i < 8U; ++i)
            u8(static_cast<std::uint8_t>(v >> (8U * i)));
    }
    void bytes(std::span<const std::byte> b)
    {
        data.insert(data.end(), b.begin(), b.end());
    }
    std::vector<std::byte> data;
};
class Reader
{
  public:
    explicit Reader(std::span<const std::byte> b) : data(b) {}
    std::uint8_t u8()
    {
        if (pos >= data.size())
            throw std::invalid_argument("Ecology snapshot truncated");
        return std::to_integer<std::uint8_t>(data[pos++]);
    }
    std::uint16_t u16()
    {
        const auto lo = u8();
        const auto hi = u8();
        return static_cast<std::uint16_t>(lo | static_cast<std::uint16_t>(hi << 8U));
    }
    std::uint32_t u24()
    {
        std::uint32_t v = 0;
        for (unsigned i = 0; i < 3U; ++i)
            v |= static_cast<std::uint32_t>(u8()) << (8U * i);
        return v;
    }
    std::uint32_t u32()
    {
        std::uint32_t v = 0;
        for (unsigned i = 0; i < 4U; ++i)
            v |= static_cast<std::uint32_t>(u8()) << (8U * i);
        return v;
    }
    std::uint64_t u64()
    {
        std::uint64_t v = 0;
        for (unsigned i = 0; i < 8U; ++i)
            v |= static_cast<std::uint64_t>(u8()) << (8U * i);
        return v;
    }
    std::vector<std::byte> take(std::size_t n)
    {
        if (n > remaining())
            throw std::invalid_argument("Ecology chunk truncated");
        std::vector<std::byte> out(data.begin() + static_cast<std::ptrdiff_t>(pos),
                                   data.begin() + static_cast<std::ptrdiff_t>(pos + n));
        pos += n;
        return out;
    }
    std::size_t remaining() const noexcept
    {
        return data.size() - pos;
    }

  private:
    std::span<const std::byte> data;
    std::size_t pos{0};
};
void write_catalog(Writer &w, const ecology::SpeciesCatalog &c)
{
    if (c.plants.empty() || c.animals.empty() || c.plants.size() > 256U || c.animals.size() > 256U)
        throw std::length_error("Species catalog exceeds canonical byte-index bounds");
    w.u32(c.schema_version);
    w.u32(c.generator_version);
    w.u64(c.world_seed);
    w.u16(static_cast<std::uint16_t>(c.plants.size()));
    w.u16(static_cast<std::uint16_t>(c.animals.size()));
    for (const auto &p : c.plants)
    {
        w.u64(p.id.value);
        w.u8(static_cast<std::uint8_t>(p.growth_form));
        w.u32(p.temperature_min_ppm);
        w.u32(p.temperature_max_ppm);
        w.u32(p.moisture_min_ppm);
        w.u32(p.moisture_max_ppm);
        w.u32(p.light_preference_ppm);
        w.u32(p.growth_rate_ppm);
        w.u24(p.biomass_capacity);
        w.u32(p.spread_rate_ppm);
        w.u32(p.forage_value_ppm);
        w.u32(p.definition_version);
    }
    for (const auto &a : c.animals)
    {
        if (a.plant_food_species.size() > 256U || a.prey_species.size() > 256U)
            throw std::length_error("Species diet count exceeds canonical bound");
        w.u64(a.id.value);
        w.u8(static_cast<std::uint8_t>(a.trophic_role));
        w.u32(a.temperature_min_ppm);
        w.u32(a.temperature_max_ppm);
        w.u32(a.moisture_min_ppm);
        w.u32(a.moisture_max_ppm);
        w.u32(a.habitat_preference_mask);
        w.u32(a.food_demand_ppm);
        w.u32(a.reproduction_rate_ppm);
        w.u32(a.mortality_rate_ppm);
        w.u32(a.carrying_need_ppm);
        w.u32(a.spread_rate_ppm);
        w.u32(a.definition_version);
        w.u16(static_cast<std::uint16_t>(a.plant_food_species.size()));
        for (auto id : a.plant_food_species)
            w.u64(id.value);
        w.u16(static_cast<std::uint16_t>(a.prey_species.size()));
        for (auto id : a.prey_species)
            w.u64(id.value);
    }
    w.u64(ecology::species_catalog_hash(c));
}
ecology::SpeciesCatalog read_catalog(Reader &r)
{
    ecology::SpeciesCatalog c{};
    c.schema_version = r.u32();
    c.generator_version = r.u32();
    c.world_seed = r.u64();
    const auto pc = r.u16(), ac = r.u16();
    if (pc == 0U || pc > 256U || ac == 0U || ac > 256U)
        throw std::invalid_argument("Species catalog count invalid");
    c.plants.reserve(pc);
    for (std::uint16_t i = 0; i < pc; ++i)
    {
        ecology::PlantSpecies p{};
        p.id = {r.u64()};
        p.growth_form = static_cast<ecology::PlantGrowthForm>(r.u8());
        p.temperature_min_ppm = r.u32();
        p.temperature_max_ppm = r.u32();
        p.moisture_min_ppm = r.u32();
        p.moisture_max_ppm = r.u32();
        p.light_preference_ppm = r.u32();
        p.growth_rate_ppm = r.u32();
        p.biomass_capacity = r.u24();
        p.spread_rate_ppm = r.u32();
        p.forage_value_ppm = r.u32();
        p.definition_version = r.u32();
        c.plants.push_back(p);
    }
    c.animals.reserve(ac);
    for (std::uint16_t i = 0; i < ac; ++i)
    {
        ecology::AnimalSpecies a{};
        a.id = {r.u64()};
        a.trophic_role = static_cast<ecology::TrophicRole>(r.u8());
        a.temperature_min_ppm = r.u32();
        a.temperature_max_ppm = r.u32();
        a.moisture_min_ppm = r.u32();
        a.moisture_max_ppm = r.u32();
        a.habitat_preference_mask = r.u32();
        a.food_demand_ppm = r.u32();
        a.reproduction_rate_ppm = r.u32();
        a.mortality_rate_ppm = r.u32();
        a.carrying_need_ppm = r.u32();
        a.spread_rate_ppm = r.u32();
        a.definition_version = r.u32();
        const auto plant_count = r.u16();
        if (plant_count > 256U)
            throw std::invalid_argument("Plant diet list too large");
        for (std::uint16_t j = 0; j < plant_count; ++j)
            a.plant_food_species.push_back({r.u64()});
        const auto prey_count = r.u16();
        if (prey_count > 256U)
            throw std::invalid_argument("Prey list too large");
        for (std::uint16_t j = 0; j < prey_count; ++j)
            a.prey_species.push_back({r.u64()});
        c.animals.push_back(std::move(a));
    }
    c.canonical_hash = r.u64();
    const auto valid = ecology::validate_species_catalog(c);
    if (!valid || c.canonical_hash != ecology::species_catalog_hash(c))
        throw std::invalid_argument("Species catalog canonical validation failed");
    return c;
}
void write_state(Writer &w, const ecology::EcologyState &s, const ecology::SpeciesCatalog &catalog)
{
    if (catalog.plants.size() > 256U || catalog.animals.size() > 256U ||
        s.plants.size() > 20'000'000U || s.populations.size() > 20'000'000U)
        throw std::length_error("Ecology canonical record count exceeds supported bounds");
    std::unordered_map<std::uint64_t, std::uint8_t> plant_indices, animal_indices;
    for (std::size_t i = 0; i < catalog.plants.size(); ++i)
        plant_indices.emplace(catalog.plants[i].id.value, static_cast<std::uint8_t>(i));
    for (std::size_t i = 0; i < catalog.animals.size(); ++i)
        animal_indices.emplace(catalog.animals[i].id.value, static_cast<std::uint8_t>(i));
    w.u32(s.schema_version);
    w.u32(s.macro_columns);
    w.u32(s.macro_rows);
    w.u64(s.last_processed_day);
    w.u64(s.last_season_transition_day);
    w.u8(s.season_index);
    w.u64(s.daily_accumulator_ticks);
    w.u64(s.seasonal_accumulator_ticks);
    w.u32(static_cast<std::uint32_t>(s.plants.size()));
    for (const auto &p : s.plants)
    {
        w.u32(p.sample_index);
        w.u8(plant_indices.at(p.species_id.value));
        w.u24(p.density_ppm);
        w.u24(p.cover_ppm);
        w.u24(p.biomass);
        w.u24(p.growth_remainder);
        w.u24(p.spread_remainder);
        w.u24(p.stress_ppm);
        w.u24(p.habitat.score_ppm);
        w.u8(static_cast<std::uint8_t>(p.habitat.classification));
    }
    w.u32(static_cast<std::uint32_t>(s.populations.size()));
    for (const auto &p : s.populations)
    {
        w.u64(p.id.value);
        w.u32(p.sample_index);
        w.u8(animal_indices.at(p.species_id.value));
        w.u64(p.count);
        w.u64(p.carrying_capacity);
        w.u24(static_cast<std::uint32_t>(p.food_demand_remainder));
        w.u24(p.reproduction_remainder);
        w.u24(p.mortality_remainder);
        w.u24(p.spread_remainder);
        w.u24(p.habitat.score_ppm);
        w.u8(static_cast<std::uint8_t>(p.habitat.classification));
    }
}
ecology::EcologyState read_state(Reader &r, const ecology::SpeciesCatalog &catalog)
{
    ecology::EcologyState s{};
    s.schema_version = r.u32();
    s.macro_columns = r.u32();
    s.macro_rows = r.u32();
    s.last_processed_day = r.u64();
    s.last_season_transition_day = r.u64();
    s.season_index = r.u8();
    s.daily_accumulator_ticks = r.u64();
    s.seasonal_accumulator_ticks = r.u64();
    const auto pc = r.u32();
    if (pc > 20'000'000U)
        throw std::invalid_argument("Plant record count exceeds cap");
    s.plants.reserve(pc);
    for (std::uint32_t i = 0; i < pc; ++i)
    {
        ecology::PlantCommunity p{};
        p.sample_index = r.u32();
        const auto index = r.u8();
        if (index >= catalog.plants.size())
            throw std::invalid_argument("Plant catalog index invalid");
        p.species_id = catalog.plants[index].id;
        p.density_ppm = r.u24();
        p.cover_ppm = r.u24();
        p.biomass = r.u24();
        p.growth_remainder = r.u24();
        p.spread_remainder = r.u24();
        p.stress_ppm = r.u24();
        p.habitat.score_ppm = r.u24();
        p.habitat.classification = static_cast<ecology::SuitabilityClass>(r.u8());
        s.plants.push_back(p);
    }
    const auto ac = r.u32();
    if (ac > 20'000'000U)
        throw std::invalid_argument("Population record count exceeds cap");
    s.populations.reserve(ac);
    for (std::uint32_t i = 0; i < ac; ++i)
    {
        ecology::AnimalPopulation p{};
        p.id = {r.u64()};
        p.sample_index = r.u32();
        const auto index = r.u8();
        if (index >= catalog.animals.size())
            throw std::invalid_argument("Animal catalog index invalid");
        p.species_id = catalog.animals[index].id;
        p.count = r.u64();
        p.carrying_capacity = r.u64();
        p.food_demand_remainder = r.u24();
        p.reproduction_remainder = r.u24();
        p.mortality_remainder = r.u24();
        p.spread_remainder = r.u24();
        p.habitat.score_ppm = r.u24();
        p.habitat.classification = static_cast<ecology::SuitabilityClass>(r.u8());
        s.populations.push_back(p);
    }
    const auto valid = ecology::validate_ecology_state(s);
    if (!valid)
        throw std::invalid_argument("Ecology state canonical validation failed");
    return s;
}
std::vector<std::byte> serialize(const ecology::SpeciesCatalog &catalog,
                                 const ecology::EcologyState &state)
{
    const auto cv = ecology::validate_species_catalog(catalog);
    const auto sv = ecology::validate_ecology_state(state);
    if (!cv || !sv)
        throw std::invalid_argument("Cannot serialize invalid ecology snapshot");
    std::uint64_t estimated = 8U + 20U + static_cast<std::uint64_t>(catalog.plants.size()) * 48U +
                              static_cast<std::uint64_t>(catalog.animals.size()) * 57U + 8U + 45U +
                              8U + static_cast<std::uint64_t>(state.plants.size()) * 27U + 4U +
                              static_cast<std::uint64_t>(state.populations.size()) * 45U + 8U;
    for (const auto &a : catalog.animals)
        estimated +=
            static_cast<std::uint64_t>(a.plant_food_species.size() + a.prey_species.size()) * 8U;
    if (estimated > maximum_snapshot_bytes)
        throw std::length_error("Ecology canonical snapshot exceeds bounded 448 MiB envelope");
    Writer w;
    w.data.reserve(static_cast<std::size_t>(estimated));
    w.u32(snapshot_magic);
    w.u32(snapshot_version);
    write_catalog(w, catalog);
    write_state(w, state, catalog);
    w.u64(ecology::ecology_state_hash(state));
    if (w.data.size() > maximum_snapshot_bytes)
        throw std::length_error("Ecology snapshot exceeds supported maximum");
    return std::move(w.data);
}
RestoredEcologySnapshot deserialize(std::span<const std::byte> bytes)
{
    Reader r(bytes);
    if (r.u32() != snapshot_magic || r.u32() != snapshot_version)
        throw std::invalid_argument("Ecology snapshot magic/version mismatch");
    RestoredEcologySnapshot result{};
    result.species_catalog = read_catalog(r);
    result.state = read_state(r, result.species_catalog);
    if (r.u64() != ecology::ecology_state_hash(result.state))
        throw std::invalid_argument("Ecology state hash mismatch");
    if (r.remaining() != 0U)
        throw std::invalid_argument("Ecology snapshot trailing bytes");
    return result;
}
std::string chunk_id(std::size_t index)
{
    char suffix[5]{};
    std::snprintf(suffix, sizeof(suffix), "%04zu", index);
    return std::string{"eldoria.ecology.chunk."} + suffix;
}
class EcologyChunk final : public SnapshotParticipant
{
  public:
    EcologyChunk(std::size_t index, std::size_t total, std::vector<std::byte> bytes)
        : index_(index), total_(total), bytes_(std::move(bytes)), id_(chunk_id(index))
    {
    }
    std::string_view participant_id() const noexcept override
    {
        return id_;
    }
    std::uint32_t schema_version() const noexcept override
    {
        return 1U;
    }
    std::vector<std::byte> capture_state() const override
    {
        Writer w;
        w.u32(chunk_magic);
        w.u32(snapshot_version);
        w.u32(static_cast<std::uint32_t>(index_));
        w.u32(static_cast<std::uint32_t>(total_));
        w.u32(static_cast<std::uint32_t>(bytes_.size()));
        w.bytes(bytes_);
        return std::move(w.data);
    }
    static std::unique_ptr<SnapshotParticipant>
    factory(std::uint32_t version, std::span<const std::byte> payload, std::size_t expected)
    {
        if (version != 1U)
            return {};
        Reader r(payload);
        if (r.u32() != chunk_magic || r.u32() != snapshot_version)
            return {};
        const auto index = r.u32(), total = r.u32(), length = r.u32();
        if (index != expected || total == 0U || total > ecology_snapshot_max_chunks ||
            index >= total || length != r.remaining())
            return {};
        return std::make_unique<EcologyChunk>(index, total, r.take(length));
    }
    std::size_t index() const noexcept
    {
        return index_;
    }
    std::size_t total() const noexcept
    {
        return total_;
    }
    const std::vector<std::byte> &bytes() const noexcept
    {
        return bytes_;
    }

  private:
    std::size_t index_, total_;
    std::vector<std::byte> bytes_;
    std::string id_;
};
} // namespace
std::vector<std::unique_ptr<SnapshotParticipant>>
create_ecology_snapshot_participants(const ecology::SpeciesCatalog &catalog,
                                     const ecology::EcologyState &state, std::size_t chunk_bytes)
{
    if (chunk_bytes == 0U || chunk_bytes > ecology_snapshot_chunk_bytes)
        throw std::invalid_argument("Ecology chunk size invalid");
    auto bytes = serialize(catalog, state);
    const auto count = (bytes.size() + chunk_bytes - 1U) / chunk_bytes;
    if (count == 0U || count > ecology_snapshot_max_chunks)
        throw std::length_error("Ecology snapshot needs too many chunks");
    std::vector<std::unique_ptr<SnapshotParticipant>> result;
    result.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto begin = i * chunk_bytes;
        const auto end = std::min(bytes.size(), begin + chunk_bytes);
        result.push_back(std::make_unique<EcologyChunk>(
            i, count,
            std::vector<std::byte>(bytes.begin() + static_cast<std::ptrdiff_t>(begin),
                                   bytes.begin() + static_cast<std::ptrdiff_t>(end))));
    }
    return result;
}
void register_ecology_snapshot_factories(SnapshotParticipantRegistry &registry)
{
    for (std::size_t i = 0; i < ecology_snapshot_max_chunks; ++i)
        registry.register_factory(chunk_id(i),
                                  [i](std::uint32_t version, std::span<const std::byte> payload)
                                  { return EcologyChunk::factory(version, payload, i); });
}
RestoredEcologySnapshot assemble_ecology_snapshot(const RestoredParticipants &restored)
{
    std::map<std::size_t, const EcologyChunk *> chunks;
    std::size_t total = 0;
    for (const auto &base : restored.active)
        if (const auto *chunk = dynamic_cast<const EcologyChunk *>(base.get()))
        {
            if (total && total != chunk->total())
                throw std::invalid_argument("Ecology chunk total mismatch");
            total = chunk->total();
            if (!chunks.emplace(chunk->index(), chunk).second)
                throw std::invalid_argument("Duplicate ecology chunk index");
        }
    if (total == 0U || chunks.size() != total)
        throw std::invalid_argument("Ecology chunks incomplete");
    std::vector<std::byte> bytes;
    for (std::size_t i = 0; i < total; ++i)
    {
        const auto it = chunks.find(i);
        if (it == chunks.end())
            throw std::invalid_argument("Ecology chunk gap");
        bytes.insert(bytes.end(), it->second->bytes().begin(), it->second->bytes().end());
    }
    return deserialize(bytes);
}
} // namespace eldoria::simulation::persistence
