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
constexpr std::size_t maximum_snapshot_bytes =
    ecology_snapshot_chunk_bytes * ecology_snapshot_max_chunks;
class Writer
{
  public:
    void u8(std::uint8_t value)
    {
        data.push_back(static_cast<std::byte>(value));
    }
    void u32(std::uint32_t value)
    {
        for (unsigned i = 0; i < 4U; ++i)
            u8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xffU));
    }
    void u64(std::uint64_t value)
    {
        for (unsigned i = 0; i < 8U; ++i)
            u8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xffU));
    }
    void var(std::uint64_t value)
    {
        while (value >= 0x80U)
        {
            u8(static_cast<std::uint8_t>(value) | 0x80U);
            value >>= 7U;
        }
        u8(static_cast<std::uint8_t>(value));
    }
    void bytes(std::span<const std::byte> value)
    {
        data.insert(data.end(), value.begin(), value.end());
    }
    std::vector<std::byte> data;
};
class Reader
{
  public:
    explicit Reader(std::span<const std::byte> value) : data(value) {}
    std::uint8_t u8()
    {
        if (pos >= data.size())
            throw std::invalid_argument("Ecology snapshot truncated");
        return std::to_integer<std::uint8_t>(data[pos++]);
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
    std::uint64_t var()
    {
        std::uint64_t v = 0;
        for (unsigned shift = 0; shift < 64U; shift += 7U)
        {
            const auto b = u8();
            if (shift == 63U && (b & 0xfeU))
                throw std::invalid_argument("Ecology varint overflow");
            v |= static_cast<std::uint64_t>(b & 0x7fU) << shift;
            if ((b & 0x80U) == 0U)
                return v;
        }
        throw std::invalid_argument("Ecology varint overflow");
    }
    std::vector<std::byte> take(std::size_t count)
    {
        if (count > remaining())
            throw std::invalid_argument("Ecology chunk truncated");
        std::vector<std::byte> out(data.begin() + static_cast<std::ptrdiff_t>(pos),
                                   data.begin() + static_cast<std::ptrdiff_t>(pos + count));
        pos += count;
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
    w.u32(c.schema_version);
    w.u32(c.generator_version);
    w.u64(c.world_seed);
    w.var(c.plants.size());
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
        w.u32(p.biomass_capacity);
        w.u32(p.spread_rate_ppm);
        w.u32(p.forage_value_ppm);
        w.u32(p.definition_version);
    }
    w.var(c.animals.size());
    for (const auto &a : c.animals)
    {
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
        w.var(a.plant_food_species.size());
        for (auto id : a.plant_food_species)
            w.u64(id.value);
        w.var(a.prey_species.size());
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
    auto count = r.var();
    if (count == 0U || count > 256U)
        throw std::invalid_argument("Plant species count invalid");
    c.plants.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i)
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
        p.biomass_capacity = r.u32();
        p.spread_rate_ppm = r.u32();
        p.forage_value_ppm = r.u32();
        p.definition_version = r.u32();
        c.plants.push_back(p);
    }
    count = r.var();
    if (count == 0U || count > 256U)
        throw std::invalid_argument("Animal species count invalid");
    c.animals.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i)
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
        auto n = r.var();
        if (n > 256U)
            throw std::invalid_argument("Plant diet count invalid");
        for (std::uint64_t j = 0; j < n; ++j)
            a.plant_food_species.push_back({r.u64()});
        n = r.var();
        if (n > 256U)
            throw std::invalid_argument("Prey list count invalid");
        for (std::uint64_t j = 0; j < n; ++j)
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
    std::unordered_map<std::uint64_t, std::uint64_t> plant_indices, animal_indices;
    for (std::size_t i = 0; i < catalog.plants.size(); ++i)
        plant_indices.emplace(catalog.plants[i].id.value, i);
    for (std::size_t i = 0; i < catalog.animals.size(); ++i)
        animal_indices.emplace(catalog.animals[i].id.value, i);
    w.u32(s.schema_version);
    w.u32(s.macro_columns);
    w.u32(s.macro_rows);
    w.u64(s.last_processed_day);
    w.u64(s.last_season_transition_day);
    w.u8(s.season_index);
    w.u64(s.daily_accumulator_ticks);
    w.u64(s.seasonal_accumulator_ticks);
    w.var(s.plants.size());
    std::uint64_t previous_sample = 0U;
    for (const auto &plant : s.plants)
    {
        w.var(static_cast<std::uint64_t>(plant.sample_index) - previous_sample);
        previous_sample = plant.sample_index;
        w.var(plant_indices.at(plant.species_id.value));
        w.var(plant.density_ppm);
        w.var(plant.cover_ppm);
        w.var(plant.biomass);
        w.var(plant.growth_remainder);
        w.var(plant.spread_remainder);
        w.var(plant.stress_ppm);
        w.var(plant.habitat.score_ppm);
        w.u8(static_cast<std::uint8_t>(plant.habitat.classification));
    }
    w.var(s.populations.size());
    for (const auto &pop : s.populations)
    {
        w.u64(pop.id.value);
        w.var(pop.sample_index);
        w.var(animal_indices.at(pop.species_id.value));
        w.var(pop.count);
        w.var(pop.carrying_capacity);
        w.var(pop.food_demand_remainder);
        w.var(pop.reproduction_remainder);
        w.var(pop.mortality_remainder);
        w.var(pop.spread_remainder);
        w.var(pop.habitat.score_ppm);
        w.u8(static_cast<std::uint8_t>(pop.habitat.classification));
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
    auto read_u32var = [&r]()
    {
        const auto v = r.var();
        if (v > std::numeric_limits<std::uint32_t>::max())
            throw std::invalid_argument("Ecology u32 varint overflow");
        return static_cast<std::uint32_t>(v);
    };
    auto count = r.var();
    if (count > 20'000'000U)
        throw std::invalid_argument("Plant record count exceeds cap");
    s.plants.reserve(static_cast<std::size_t>(count));
    std::uint64_t previous_sample = 0U;
    for (std::uint64_t i = 0; i < count; ++i)
    {
        const auto delta = r.var();
        if (delta > std::numeric_limits<std::uint32_t>::max() - previous_sample)
            throw std::invalid_argument("Plant sample delta overflow");
        const auto sample = previous_sample + delta;
        previous_sample = sample;
        const auto species_index = r.var();
        if (species_index >= catalog.plants.size())
            throw std::invalid_argument("Plant species index outside catalog");
        ecology::PlantCommunity plant{};
        plant.sample_index = static_cast<ecology::MacroSampleIndex>(sample);
        plant.species_id = catalog.plants[static_cast<std::size_t>(species_index)].id;
        plant.density_ppm = read_u32var();
        plant.cover_ppm = read_u32var();
        plant.biomass = read_u32var();
        plant.growth_remainder = read_u32var();
        plant.spread_remainder = read_u32var();
        plant.stress_ppm = read_u32var();
        plant.habitat.score_ppm = read_u32var();
        plant.habitat.classification = static_cast<ecology::SuitabilityClass>(r.u8());
        s.plants.push_back(plant);
    }
    count = r.var();
    if (count > 20'000'000U)
        throw std::invalid_argument("Population record count exceeds cap");
    s.populations.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i)
    {
        ecology::AnimalPopulation pop{};
        pop.id = {r.u64()};
        pop.sample_index = read_u32var();
        const auto species_index = r.var();
        if (species_index >= catalog.animals.size())
            throw std::invalid_argument("Animal species index outside catalog");
        pop.species_id = catalog.animals[static_cast<std::size_t>(species_index)].id;
        pop.count = r.var();
        pop.carrying_capacity = r.var();
        pop.food_demand_remainder = r.var();
        pop.reproduction_remainder = read_u32var();
        pop.mortality_remainder = read_u32var();
        pop.spread_remainder = read_u32var();
        pop.habitat.score_ppm = read_u32var();
        pop.habitat.classification = static_cast<ecology::SuitabilityClass>(r.u8());
        s.populations.push_back(pop);
    }
    const auto valid = ecology::validate_ecology_state(s);
    if (!valid)
        throw std::invalid_argument("Ecology state canonical validation failed");
    return s;
}
std::vector<std::byte> serialize(const ecology::SpeciesCatalog &catalog,
                                 const ecology::EcologyState &state)
{
    if (!ecology::validate_species_catalog(catalog) || !ecology::validate_ecology_state(state))
        throw std::invalid_argument("Cannot serialize invalid ecology snapshot");
    Writer w;
    w.u32(snapshot_magic);
    w.u32(snapshot_version);
    write_catalog(w, catalog);
    write_state(w, state, catalog);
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
