#include "eldoria/resources/natural_resources.hpp"
#include "eldoria/core/random/deterministic_rng.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <span>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
namespace eldoria::resources
{
namespace
{
constexpr std::uint64_t F = 14695981039346656037ULL, P = 1099511628211ULL;
void b(std::uint64_t &h, std::uint8_t x) noexcept
{
    h ^= x;
    h *= P;
}
template <class T> void le(std::uint64_t &h, T x) noexcept
{
    static_assert(std::is_unsigned_v<T>);
    for (std::size_t i = 0; i < sizeof(T); ++i)
    {
        b(h, static_cast<std::uint8_t>(x & 255U));
        x >>= 8U;
    }
}
void str(std::uint64_t &h, std::string_view s) noexcept
{
    le(h, static_cast<std::uint32_t>(s.size()));
    for (unsigned char c : s)
        b(h, c);
}
using C = ResourceCategory;
using A = ResourceAccessClass;
using R = ResourceRenewability;
using S = ResourceProviderStatus;
struct D
{
    std::string_view id, name;
    C c;
    A a;
    R r;
    S p;
    std::uint64_t cap;
};
const std::vector<ResourceTypeDefinition> &defs()
{
    static const auto v = []
    {
        constexpr auto block = S::blocked_missing_ecology_harvest_provider, active = S::active_v1;
        constexpr auto bio = C::biological, min = C::construction_mineral, ore = C::metal_ore,
                       en = C::energy_chemical;
        constexpr auto core = A::core_essential, prog = A::progression, rare = A::rare_strategic;
        constexpr auto renew = R::renewable, nr = R::non_renewable;
        const D d[] = {
            {"BIO_ANIMAL_BIOMASS", "Hayvansal biyokütle", bio, prog, renew, block, 100000},
            {"BIO_ANIMAL_FAT", "Hayvansal yağ", bio, prog, renew, block, 100000},
            {"BIO_BONE", "Kemik", bio, prog, renew, block, 100000},
            {"BIO_EDIBLE_PLANTS", "Yenilebilir bitkiler", bio, core, renew, block, 100000},
            {"BIO_FIBER", "Bitkisel lif", bio, prog, renew, block, 100000},
            {"BIO_FUNGI", "Mantar", bio, prog, renew, block, 100000},
            {"BIO_HIDE", "Ham deri", bio, prog, renew, block, 100000},
            {"BIO_MARINE_BIOMASS", "Deniz biyokütlesi", bio, prog, renew, block, 100000},
            {"BIO_PLANT_BIOMASS", "Bitkisel biyokütle", bio, core, renew, block, 100000},
            {"BIO_REEDS", "Kamış/saz", bio, prog, renew, block, 100000},
            {"BIO_RESIN", "Reçine", bio, prog, renew, block, 100000},
            {"BIO_WILD_FRUIT", "Yabani meyve", bio, core, renew, block, 100000},
            {"BIO_WOOD", "Odunsu biyokütle", bio, core, renew, block, 100000},
            {"BIO_WOOL", "Yün", bio, prog, renew, block, 100000},
            {"CHEM_SALT", "Doğal tuz", en, prog, nr, active, 250000},
            {"CHEM_SULFUR", "Kükürt", en, rare, nr, active, 75000},
            {"ENR_COAL", "Kömür", en, prog, nr, active, 200000},
            {"ENR_NATURAL_GAS", "Doğal gaz", en, rare, nr, active, 75000},
            {"ENR_OIL", "Ham petrol", en, rare, nr, active, 75000},
            {"ENR_PEAT", "Turba", en, prog, R::slow_forming_nonrenewable_for_v1, active, 150000},
            {"GEM_DIAMOND", "Elmas", C::gemstone, rare, nr, active, 25000},
            {"GEM_EMERALD", "Zümrüt", C::gemstone, rare, nr, active, 25000},
            {"GEM_RUBY", "Yakut", C::gemstone, rare, nr, active, 25000},
            {"GEM_SAPPHIRE", "Safir", C::gemstone, rare, nr, active, 25000},
            {"MIN_BASALT", "Bazalt", min, prog, nr, active, 300000},
            {"MIN_CLAY", "Kil", min, core, nr, active, 400000},
            {"MIN_GRANITE", "Granit", min, prog, nr, active, 300000},
            {"MIN_GRAVEL", "Çakıl", min, core, nr, active, 400000},
            {"MIN_GYPSUM", "Alçı taşı", min, prog, nr, active, 250000},
            {"MIN_LIMESTONE", "Kireç taşı", min, prog, nr, active, 300000},
            {"MIN_MARBLE", "Mermer", min, prog, nr, active, 200000},
            {"MIN_OBSIDIAN", "Obsidyen", min, rare, nr, active, 50000},
            {"MIN_SAND", "Kum", min, core, nr, active, 500000},
            {"MIN_STONE", "Taş", min, core, nr, active, 500000},
            {"ORE_BAUXITE", "Boksit", ore, prog, nr, active, 150000},
            {"ORE_CHROMIUM", "Krom", ore, prog, nr, active, 100000},
            {"ORE_COBALT", "Kobalt", ore, prog, nr, active, 100000},
            {"ORE_COPPER", "Bakır", ore, prog, nr, active, 200000},
            {"ORE_GOLD", "Altın", ore, rare, nr, active, 50000},
            {"ORE_IRON", "Demir", ore, prog, nr, active, 300000},
            {"ORE_LEAD", "Kurşun", ore, prog, nr, active, 150000},
            {"ORE_MANGANESE", "Manganez", ore, prog, nr, active, 150000},
            {"ORE_NICKEL", "Nikel", ore, prog, nr, active, 100000},
            {"ORE_SILVER", "Gümüş", ore, rare, nr, active, 50000},
            {"ORE_TIN", "Kalay", ore, prog, nr, active, 150000},
            {"ORE_ZINC", "Çinko", ore, prog, nr, active, 150000},
            {"WATER_FRESH", "Tatlı su", C::water, core, R::cyclic_environmental, active, 1000000},
            {"WATER_SALT", "Tuzlu su", C::water, prog, R::cyclic_environmental, active, 1000000}};
        static_assert(std::size(d) == 48);
        std::vector<ResourceTypeDefinition> o;
        o.reserve(48);
        for (std::size_t i = 0; i < std::size(d); ++i)
        {
            std::uint64_t code = F;
            for (unsigned char ch : d[i].id)
            {
                code ^= ch;
                code *= P;
            }
            if (code == 0U)
                code = 1U;
            if (std::any_of(o.begin(), o.end(), [&](const auto &x) { return x.id.value == code; }))
                throw std::logic_error("ResourceTypeId canonical-name hash collision");
            ResourceTypeDefinition def{
                ResourceTypeId{code}, d[i].id, d[i].name, d[i].c, d[i].a, d[i].r, d[i].p, d[i].cap};
            def.stock_unit = d[i].id.starts_with("BIO_") ? "biomass-unit"
                             : (d[i].id.starts_with("WATER_") || d[i].id == "ENR_OIL" ||
                                d[i].id == "ENR_NATURAL_GAS")
                                 ? "volume-unit"
                             : d[i].id.starts_with("GEM_") ? "piece-unit"
                                                           : "mass-unit";
            def.suitability_rule_id = d[i].id == "WATER_FRESH"  ? "hydrology.fresh-water.v1"
                                      : d[i].id == "WATER_SALT" ? "hydrology.salt-water.v1"
                                      : d[i].id == "MIN_CLAY"   ? "geology.basin-clay.v1"
                                      : (d[i].id == "MIN_SAND" || d[i].id == "MIN_GRAVEL")
                                          ? "geology.alluvial-sand-gravel.v1"
                                      : d[i].id == "MIN_OBSIDIAN" ? "geology.mountain-obsidian.v1"
                                      : d[i].c == C::biological
                                          ? "ecology.provider-gated.v1"
                                          : "geology.abstract-land-potential.v1";
            def.renewal_rule_id = d[i].c == C::biological ? "ecology.authoritative-growth.v1"
                                  : d[i].r == R::cyclic_environmental ? "hydrology.daily-cycle.v1"
                                  : d[i].r == R::slow_forming_nonrenewable_for_v1
                                      ? "geology.slow-formation.v1"
                                      : "none.v1";
            def.natural_loss_rule_id = d[i].c == C::biological    ? "ecology.authoritative-loss.v1"
                                       : d[i].id == "WATER_FRESH" ? "hydrology.evaporation-loss.v1"
                                       : d[i].id == "WATER_SALT"  ? "hydrology.no-depletion-loss.v1"
                                                                  : "none.v1";
            def.consumption_channel = d[i].c == C::biological ? "gy07-harvest"
                                      : d[i].c == C::water    ? "hydrological-extraction"
                                      : d[i].c == C::construction_mineral ? "mineral-extraction"
                                      : d[i].c == C::metal_ore            ? "ore-extraction"
                                      : d[i].c == C::energy_chemical      ? "chemical-extraction"
                                                                          : "strategic-extraction";
            def.habitat_mask =
                (d[i].id == "WATER_SALT" || d[i].id == "BIO_MARINE_BIOMASS") ? 0x1000U : 0x0FFFU;
            def.requires_mountain = d[i].id == "MIN_OBSIDIAN";
            def.base_presence_ppm = d[i].a == A::core_essential   ? 300000U
                                    : d[i].a == A::rare_strategic ? 50000U
                                                                  : 180000U;
            def.minimum_density_ppm = d[i].a == A::core_essential   ? 100000U
                                      : d[i].a == A::rare_strategic ? 10000U
                                                                    : 50000U;
            def.maximum_density_ppm = d[i].a == A::core_essential   ? 800000U
                                      : d[i].a == A::rare_strategic ? 250000U
                                                                    : 500000U;
            o.push_back(def);
        }
        return o;
    }();
    return v;
}
bool active(const ResourceTypeDefinition &d)
{
    return d.provider == S::active_v1;
}
std::uint32_t potential(const ResourceTypeDefinition &d, const generation::MacroGeographySample &g,
                        const generation::ClimateBiomesSample &c)
{
    const auto code = static_cast<std::uint8_t>(c.biome);
    const std::uint16_t sample_habitat = g.is_land && generation::is_land_biome(c.biome)
                                             ? static_cast<std::uint16_t>(1U << (code - 1U))
                                             : (!g.is_land ? 0x1000U : 0U);
    if ((d.habitat_mask & sample_habitat) == 0U || g.elevation < d.minimum_elevation ||
        g.elevation > d.maximum_elevation || (d.requires_mountain && !g.is_mountain))
        return 0U;
    if (d.suitability_rule_id == "hydrology.salt-water.v1")
        return 900000U;
    if (d.suitability_rule_id == "hydrology.fresh-water.v1")
        return g.basin_id ? 850000U : 450000U;
    if (!g.is_land)
        return 0U;
    std::uint64_t rain = 0;
    for (const auto &season : c.seasons)
        rain += season.precipitation_milli;
    auto q =
        std::min(1000000U,
                 500000U + static_cast<std::uint32_t>(std::min<std::uint64_t>(250000U, rain / 2U)));
    if (g.is_mountain)
        q = std::min(1000000U, q + 120000U);
    if (g.basin_id)
        q = std::min(1000000U, q + 50000U);
    if (d.suitability_rule_id == "geology.basin-clay.v1" && !g.basin_id)
        q = q > 150000U ? q - 150000U : 0U;
    if (d.suitability_rule_id == "geology.alluvial-sand-gravel.v1" &&
        g.downstream_sample_index == generation::no_downstream_sample)
        q = q > 150000U ? q - 150000U : 0U;
    return q;
}
bool guarantee(const ResourceTypeDefinition &d)
{
    return active(d) && d.access_class != A::rare_strategic;
}
std::uint64_t ledger_hash(const ResourceDailyLedger &l) noexcept
{
    auto h = F;
    le(h, l.completed_world_day);
    le(h, static_cast<std::uint32_t>(l.entries.size()));
    for (const auto &e : l.entries)
    {
        le(h, e.sample_index);
        le(h, e.type.value);
        le(h, e.start_units);
        le(h, e.regeneration_applied_units);
        le(h, e.capacity_overflow_units);
        le(h, e.requested_extraction_units);
        le(h, e.actual_extraction_units);
        le(h, e.unfulfilled_demand_units);
        le(h, e.natural_loss_applied_units);
        le(h, e.end_units);
    }
    return h;
}
} // namespace

core::Result<std::vector<EcologicalPlantBiomassAggregate>>
aggregate_ecological_plant_biomass(const ecology::EcologyState &state)
{
    const auto valid = ecology::validate_ecology_state(state);
    if (!valid)
        return core::Result<std::vector<EcologicalPlantBiomassAggregate>>::failure(valid.error());

    std::vector<EcologicalPlantBiomassAggregate> result;
    const auto sample_count = static_cast<std::uint64_t>(state.macro_columns) * state.macro_rows;
    result.reserve(
        static_cast<std::size_t>(std::min<std::uint64_t>(state.plants.size(), sample_count)));
    for (const auto &plant : state.plants)
    {
        if (plant.biomass == 0U)
            continue;
        if (result.empty() || result.back().sample_index != plant.sample_index)
        {
            result.push_back({plant.sample_index, plant.biomass});
            continue;
        }
        auto &aggregate = result.back().biomass_value;
        if (aggregate > std::numeric_limits<std::uint64_t>::max() - plant.biomass)
            return core::Result<std::vector<EcologicalPlantBiomassAggregate>>::failure(
                {core::ErrorCode::overflow, "Ecological plant biomass aggregate overflow"});
        aggregate += plant.biomass;
    }
    return core::Result<std::vector<EcologicalPlantBiomassAggregate>>::success(std::move(result));
}

const std::vector<ResourceTypeDefinition> &resource_catalog() noexcept
{
    return defs();
}
const ResourceTypeDefinition *find_resource_type(ResourceTypeId id) noexcept
{
    if (!id)
        return nullptr;
    const auto &v = defs();
    auto i = std::find_if(v.begin(), v.end(), [&](const auto &d) { return d.id == id; });
    return i == v.end() ? nullptr : &*i;
}
const ResourceTypeDefinition *find_resource_type(std::string_view id) noexcept
{
    const auto &v = defs();
    auto i = std::lower_bound(v.begin(), v.end(), id,
                              [](const auto &d, std::string_view s) { return d.canonical_id < s; });
    return i != v.end() && i->canonical_id == id ? &*i : nullptr;
}
std::uint64_t resource_catalog_canonical_hash() noexcept
{
    auto h = F;
    le(h, resource_catalog_schema_version);
    le(h, resource_catalog_major);
    le(h, resource_catalog_minor);
    le(h, resource_catalog_patch);
    le(h, static_cast<std::uint32_t>(defs().size()));
    for (const auto &d : defs())
    {
        le(h, d.id.value);
        str(h, d.canonical_id);
        str(h, d.display_name);
        b(h, static_cast<std::uint8_t>(d.category));
        b(h, static_cast<std::uint8_t>(d.access_class));
        b(h, static_cast<std::uint8_t>(d.renewability));
        b(h, static_cast<std::uint8_t>(d.provider));
        str(h, d.stock_unit);
        str(h, d.suitability_rule_id);
        le(h, d.suitability_rule_version);
        str(h, d.renewal_rule_id);
        le(h, d.renewal_rule_version);
        str(h, d.natural_loss_rule_id);
        le(h, d.natural_loss_rule_version);
        str(h, d.consumption_channel);
        le(h, d.habitat_mask);
        b(h, d.requires_mountain ? 1U : 0U);
        le(h, static_cast<std::uint32_t>(d.minimum_elevation));
        le(h, static_cast<std::uint32_t>(d.maximum_elevation));
        le(h, d.base_presence_ppm);
        le(h, d.minimum_density_ppm);
        le(h, d.maximum_density_ppm);
        le(h, d.capacity_units);
    }
    return h;
}
core::Result<void>
validate_resource_generation_configuration(const ResourceGenerationConfiguration &c)
{
    if (c.schema_version != 2)
        return core::Result<void>::failure(
            {core::ErrorCode::unsupported, "Resource config schema unsupported"});
    if (!c.presence_threshold_ppm || c.presence_threshold_ppm > 1000000 ||
        c.minimum_potential_ppm > 1000000 || !c.minimum_core_reserve_units ||
        !c.minimum_progression_reserve_units || !c.minimum_accessible_deposit_count ||
        c.minimum_accessible_deposit_count > 32U)
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range, "Resource thresholds must be 1..1000000 ppm"});
    return core::Result<void>::success();
}
core::Result<void> NaturalResourceWorld::validate() const
{
    if (schema_version != resource_world_schema_version || catalog_schema_version != 1 ||
        generator_version != 1 || distribution_config_version != 2)
        return core::Result<void>::failure(
            {core::ErrorCode::unsupported, "Resource artifact version unsupported"});
    if (!world_id || !columns || !rows || !presence_threshold_ppm ||
        presence_threshold_ppm > 1000000 || minimum_potential_ppm > 1000000 ||
        catalog_hash != resource_catalog_canonical_hash() || !canonical_hash || !snapshot_hash ||
        !ledger_chain_hash || ledger_sequence != last_processed_day ||
        !minimum_core_reserve_units || !minimum_progression_reserve_units ||
        !minimum_accessible_deposit_count || minimum_accessible_deposit_count > 32U ||
        world_profile == ResourceWorldProfile::automatic ||
        static_cast<std::uint8_t>(world_profile) >
            static_cast<std::uint8_t>(ResourceWorldProfile::custom) ||
        metadata_hash != calculate_metadata_hash() || snapshot_hash != calculate_snapshot_hash())
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Resource world identity/catalog/config fingerprint invalid"});
    auto n = static_cast<std::uint64_t>(columns) * rows;
    if (n > static_cast<std::uint64_t>(UINT32_MAX) + 1ULL)
        return core::Result<void>::failure(
            {core::ErrorCode::out_of_range, "Resource grid exceeds uint32 indexing"});
    ResourceStock prev{};
    bool first = true;
    for (const auto &s : stocks)
    {
        auto *d = find_resource_type(s.type);
        if (!d || !active(*d) || s.sample_index >= n || !s.capacity_units ||
            s.capacity_units > d->capacity_units || s.amount_units > s.capacity_units ||
            s.potential_ppm > 1000000)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state, "Resource stock invariant failed"});
        if (!first &&
            std::tie(prev.sample_index, prev.type.value) >= std::tie(s.sample_index, s.type.value))
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state, "Stocks must be sorted and unique"});
        prev = s;
        first = false;
    }
    if (last_processed_day == 0U && canonical_hash != calculate_canonical_hash())
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state, "Resource hash mismatch"});
    return core::Result<void>::success();
}
std::uint64_t NaturalResourceWorld::calculate_canonical_hash() const noexcept
{
    auto h = F;
    le(h, schema_version);
    le(h, catalog_schema_version);
    le(h, catalog_hash);
    le(h, columns);
    le(h, rows);
    le(h, static_cast<std::uint32_t>(stocks.size()));
    for (const auto &s : stocks)
    {
        le(h, s.sample_index);
        le(h, s.type.value);
        le(h, s.amount_units);
        le(h, s.capacity_units);
        le(h, s.potential_ppm);
    }
    return h;
}
std::uint64_t NaturalResourceWorld::calculate_snapshot_hash() const noexcept
{
    auto h = F;
    le(h, world_id);
    le(h, seed);
    le(h, catalog_hash);
    le(h, canonical_hash);
    le(h, metadata_hash);
    le(h, last_processed_day);
    le(h, ledger_sequence);
    le(h, ledger_chain_hash);
    le(h, static_cast<std::uint32_t>(stocks.size()));
    for (const auto &s : stocks)
    {
        le(h, s.sample_index);
        le(h, s.type.value);
        le(h, s.amount_units);
        le(h, s.capacity_units);
        le(h, s.potential_ppm);
    }
    return h;
}
std::uint64_t NaturalResourceWorld::calculate_metadata_hash() const noexcept
{
    auto h = F;
    le(h, world_id);
    le(h, seed);
    le(h, generator_version);
    le(h, distribution_config_version);
    le(h, presence_threshold_ppm);
    le(h, minimum_potential_ppm);
    le(h, static_cast<std::uint8_t>(world_profile));
    le(h, minimum_core_reserve_units);
    le(h, minimum_progression_reserve_units);
    le(h, minimum_accessible_deposit_count);
    str(h, resource_generator_identity);
    str(h, resource_rng_domain_prefix);
    le(h, geography_hash);
    le(h, climate_hash);
    return h;
}
core::Result<NaturalResourceWorld>
generate_natural_resources(generation::GenerationContext &ctx, const generation::MacroGeography &g,
                           const generation::ClimateBiomes &c,
                           const ResourceGenerationConfiguration &cfg)
{
    auto cv = validate_resource_generation_configuration(cfg);
    if (!cv)
        return core::Result<NaturalResourceWorld>::failure(cv.error());
    auto gv = g.validate();
    if (!gv)
        return core::Result<NaturalResourceWorld>::failure(gv.error());
    auto bv = c.validate();
    if (!bv)
        return core::Result<NaturalResourceWorld>::failure(bv.error());
    if (g.world_id.value != c.world_id.value || g.seed != ctx.configuration().seed.value() ||
        c.seed != ctx.configuration().seed.value() || g.columns != c.columns || g.rows != c.rows ||
        g.samples.size() != c.samples.size() ||
        g.world_id.value != ctx.world_definition().id.value || g.samples.size() > UINT32_MAX)
        return core::Result<NaturalResourceWorld>::failure(
            {core::ErrorCode::invalid_state,
             "Upstream geography/climate world, seed and grid mismatch"});
    auto resolved_profile = cfg.profile;
    auto core_reserve = cfg.minimum_core_reserve_units;
    auto progression_reserve = cfg.minimum_progression_reserve_units;
    const auto set_profile =
        [&](ResourceWorldProfile profile, std::uint64_t core, std::uint64_t progression)
    {
        resolved_profile = profile;
        core_reserve = core;
        progression_reserve = progression;
    };
    if (cfg.profile == ResourceWorldProfile::automatic)
    {
        if (g.columns == 128U && g.rows == 64U)
            set_profile(ResourceWorldProfile::small_128x64, 10000U, 5000U);
        else if (g.columns == 512U && g.rows == 256U)
            set_profile(ResourceWorldProfile::medium_512x256, 50000U, 25000U);
        else if (g.columns == 2048U && g.rows == 1024U)
            set_profile(ResourceWorldProfile::large_2048x1024, 250000U, 125000U);
        else
            set_profile(ResourceWorldProfile::custom, cfg.minimum_core_reserve_units,
                        cfg.minimum_progression_reserve_units);
    }
    else if (cfg.profile == ResourceWorldProfile::small_128x64)
    {
        if (g.columns != 128U || g.rows != 64U)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_argument, "Small resource profile dimensions mismatch"});
        set_profile(cfg.profile, 10000U, 5000U);
    }
    else if (cfg.profile == ResourceWorldProfile::medium_512x256)
    {
        if (g.columns != 512U || g.rows != 256U)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_argument, "Medium resource profile dimensions mismatch"});
        set_profile(cfg.profile, 50000U, 25000U);
    }
    else if (cfg.profile == ResourceWorldProfile::large_2048x1024)
    {
        if (g.columns != 2048U || g.rows != 1024U)
            return core::Result<NaturalResourceWorld>::failure(
                {core::ErrorCode::invalid_argument, "Large resource profile dimensions mismatch"});
        set_profile(cfg.profile, 250000U, 125000U);
    }
    else if (cfg.profile != ResourceWorldProfile::custom)
        return core::Result<NaturalResourceWorld>::failure(
            {core::ErrorCode::invalid_argument, "Unknown resource world profile"});

    NaturalResourceWorld w{};
    w.world_profile = resolved_profile;
    w.minimum_core_reserve_units = core_reserve;
    w.minimum_progression_reserve_units = progression_reserve;
    w.minimum_accessible_deposit_count = cfg.minimum_accessible_deposit_count;
    w.world_id = g.world_id.value;
    w.seed = g.seed;
    w.columns = g.columns;
    w.rows = g.rows;
    w.distribution_config_version = resource_distribution_config_version;
    w.catalog_hash = resource_catalog_canonical_hash();
    w.presence_threshold_ppm = cfg.presence_threshold_ppm;
    w.minimum_potential_ppm = cfg.minimum_potential_ppm;
    w.geography_hash = g.content_hash();
    w.climate_hash = c.content_hash;
    for (const auto &d : defs())
    {
        if (!active(d))
            continue;
        const auto resource_stock_begin = w.stocks.size();
        auto rr = ctx.create_rng(std::string{resource_rng_domain_prefix} + "/" +
                                 std::string(d.canonical_id));
        if (!rr)
            return core::Result<NaturalResourceWorld>::failure(rr.error());
        auto rng = rr.value();
        std::map<std::uint32_t, std::vector<std::size_t>> eligible_by_landmass;
        for (std::size_t i = 0; i < g.samples.size(); ++i)
        {
            auto p = potential(d, g.samples[i], c.samples[i]);
            if (p < cfg.minimum_potential_ppm)
                continue;
            eligible_by_landmass[g.samples[i].landmass_id].push_back(i);
            const auto scaled_presence =
                std::min<std::uint64_t>(1000000U, static_cast<std::uint64_t>(d.base_presence_ppm) *
                                                      cfg.presence_threshold_ppm / 180000U);
            auto threshold = static_cast<std::uint32_t>(scaled_presence * p / 1000000U);
            if (rng.bounded(1000000U) < threshold)
            {
                const auto density =
                    d.minimum_density_ppm +
                    rng.bounded(d.maximum_density_ppm - d.minimum_density_ppm + 1U);
                auto amount = std::max<std::uint64_t>(1U, d.capacity_units * density / 1000000U);
                w.stocks.push_back(
                    {static_cast<std::uint32_t>(i), d.id, amount, d.capacity_units, p});
            }
        }
        if (guarantee(d))
        {
            if (eligible_by_landmass.empty())
                return core::Result<NaturalResourceWorld>::failure(
                    {core::ErrorCode::invalid_state,
                     "No eligible connected landmass/habitat for guaranteed source " +
                         std::string(d.canonical_id)});
            bool has_major = false;
            for (const auto &entry : eligible_by_landmass)
                if (std::any_of(entry.second.begin(), entry.second.end(),
                                [&](auto sample) {
                                    return g.samples[sample].landmass_kind ==
                                           generation::LandmassKind::major;
                                }))
                    has_major = true;
            std::uint32_t selected_landmass = eligible_by_landmass.begin()->first;
            std::size_t selected_count = 0;
            for (const auto &[landmass, samples] : eligible_by_landmass)
            {
                const bool major = std::any_of(
                    samples.begin(), samples.end(), [&](auto sample)
                    { return g.samples[sample].landmass_kind == generation::LandmassKind::major; });
                if (has_major && !major)
                    continue;
                if (samples.size() > selected_count)
                {
                    selected_landmass = landmass;
                    selected_count = samples.size();
                }
            }
            const auto &eligible = eligible_by_landmass.at(selected_landmass);
            const auto required_units = d.access_class == A::core_essential
                                            ? w.minimum_core_reserve_units
                                            : w.minimum_progression_reserve_units;
            std::vector<std::uint8_t> has_stock(g.samples.size(), 0U);
            std::uint64_t accessible_units = 0U;
            std::uint32_t accessible_deposits = 0U;
            for (std::size_t stock_index = resource_stock_begin; stock_index < w.stocks.size();
                 ++stock_index)
            {
                const auto &stock = w.stocks[stock_index];
                has_stock[stock.sample_index] = 1U;
                if (g.samples[stock.sample_index].landmass_id == selected_landmass)
                {
                    accessible_units += stock.amount_units;
                    ++accessible_deposits;
                }
            }
            for (std::size_t stock_index = resource_stock_begin;
                 stock_index < w.stocks.size() && accessible_units < required_units; ++stock_index)
            {
                auto &stock = w.stocks[stock_index];
                if (g.samples[stock.sample_index].landmass_id == selected_landmass &&
                    stock.amount_units < stock.capacity_units)
                {
                    const auto increase = std::min(required_units - accessible_units,
                                                   stock.capacity_units - stock.amount_units);
                    stock.amount_units += increase;
                    accessible_units += increase;
                }
            }
            std::vector<std::size_t> candidates;
            for (auto sample : eligible)
                if (has_stock[sample] == 0U)
                    candidates.push_back(sample);
            while (accessible_units < required_units ||
                   accessible_deposits < w.minimum_accessible_deposit_count)
            {
                if (candidates.empty())
                    return core::Result<NaturalResourceWorld>::failure(
                        {core::ErrorCode::invalid_state,
                         "Accessible reserve minimum cannot be satisfied for " +
                             std::string(d.canonical_id)});
                const auto chosen = rng.bounded(static_cast<std::uint32_t>(candidates.size()));
                const auto sample = candidates[chosen];
                candidates[chosen] = candidates.back();
                candidates.pop_back();
                const auto minimum_density = std::max<std::uint64_t>(
                    1U, d.capacity_units * d.minimum_density_ppm / 1000000U);
                const auto remaining =
                    required_units > accessible_units ? required_units - accessible_units : 0U;
                const auto amount =
                    std::min(d.capacity_units, std::max(minimum_density, remaining));
                w.stocks.push_back({static_cast<std::uint32_t>(sample), d.id, amount,
                                    d.capacity_units,
                                    potential(d, g.samples[sample], c.samples[sample])});
                has_stock[sample] = 1U;
                accessible_units += amount;
                ++accessible_deposits;
            }
        }
    }
    std::sort(w.stocks.begin(), w.stocks.end(),
              [](const auto &a, const auto &z) {
                  return std::tie(a.sample_index, a.type.value) <
                         std::tie(z.sample_index, z.type.value);
              });
    w.canonical_hash = w.calculate_canonical_hash();
    w.metadata_hash = w.calculate_metadata_hash();
    w.ledger_chain_hash = F;
    w.snapshot_hash = w.calculate_snapshot_hash();
    auto v = w.validate();
    if (!v)
        return core::Result<NaturalResourceWorld>::failure(v.error());
    auto put = ctx.put_output(std::string{resource_generation_output_key}, w);
    if (!put)
        return core::Result<NaturalResourceWorld>::failure(put.error());
    return core::Result<NaturalResourceWorld>::success(std::move(w));
}
core::Result<ResourceDailyLedger>
apply_resource_daily_cycle(NaturalResourceWorld &w, const std::vector<ResourceDailyDelta> &deltas,
                           std::uint64_t day)
{
    auto v = w.validate();
    if (!v)
        return core::Result<ResourceDailyLedger>::failure(v.error());
    if (!day || w.last_processed_day == UINT64_MAX || day != w.last_processed_day + 1)
        return core::Result<ResourceDailyLedger>::failure(
            {core::ErrorCode::invalid_state, "Daily cycle must advance exactly one world day"});
    const auto key_less = [](const auto &a, const auto &z)
    { return std::tie(a.sample_index, a.type.value) < std::tie(z.sample_index, z.type.value); };
    std::vector<ResourceDailyDelta> sorted;
    const std::vector<ResourceDailyDelta> *ordered = &deltas;
    if (!std::is_sorted(deltas.begin(), deltas.end(), key_less))
    {
        sorted = deltas;
        std::sort(sorted.begin(), sorted.end(), key_less);
        ordered = &sorted;
    }
    const auto &ds = *ordered;
    for (std::size_t i = 0; i < ds.size(); ++i)
    {
        auto *d = find_resource_type(ds[i].type);
        if (!d || !active(*d))
            return core::Result<ResourceDailyLedger>::failure(
                {core::ErrorCode::invalid_argument, "Inactive resource in daily delta"});
        if (i && ds[i - 1].sample_index == ds[i].sample_index && ds[i - 1].type == ds[i].type)
            return core::Result<ResourceDailyLedger>::failure(
                {core::ErrorCode::invalid_argument, "Duplicate daily stock key"});
        if (ds[i].regeneration_units && d->renewability != R::renewable &&
            d->renewability != R::cyclic_environmental)
            return core::Result<ResourceDailyLedger>::failure(
                {core::ErrorCode::invalid_argument, "Nonrenewable regeneration rejected"});
        if (ds[i].natural_loss_units &&
            (d->natural_loss_rule_id == "none.v1" ||
             d->natural_loss_rule_id == "hydrology.no-depletion-loss.v1"))
            return core::Result<ResourceDailyLedger>::failure(
                {core::ErrorCode::invalid_argument,
                 "Natural loss is forbidden by the catalog rule"});
    }
    auto staged = w;
    ResourceDailyLedger l{};
    l.completed_world_day = day;
    l.entries.reserve(ds.size());
    for (const auto &d : ds)
    {
        auto i = std::lower_bound(staged.stocks.begin(), staged.stocks.end(),
                                  std::tie(d.sample_index, d.type.value),
                                  [](const auto &s, const auto &k)
                                  { return std::tie(s.sample_index, s.type.value) < k; });
        if (i == staged.stocks.end() || i->sample_index != d.sample_index || i->type != d.type)
            return core::Result<ResourceDailyLedger>::failure(
                {core::ErrorCode::not_found, "Delta references absent stock"});
        auto start = i->amount_units, free = i->capacity_units - start,
             regen = std::min(d.regeneration_units, free), overflow = d.regeneration_units - regen,
             after = start + regen, ex = std::min(d.requested_extraction_units, after),
             un = d.requested_extraction_units - ex, post = after - ex,
             loss = std::min(d.natural_loss_units, post), end = post - loss;
        i->amount_units = end;
        l.entries.push_back({d.sample_index, d.type, start, regen, overflow,
                             d.requested_extraction_units, ex, un, loss, end});
    }
    staged.last_processed_day = day;
    staged.ledger_sequence = day;
    l.canonical_hash = ledger_hash(l);
    auto chain = F;
    le(chain, staged.ledger_chain_hash);
    le(chain, day);
    le(chain, l.canonical_hash);
    staged.ledger_chain_hash = chain;
    staged.snapshot_hash = staged.calculate_snapshot_hash();
    auto sv = staged.validate();
    if (!sv)
        return core::Result<ResourceDailyLedger>::failure(sv.error());
    w = std::move(staged);
    return core::Result<ResourceDailyLedger>::success(std::move(l));
}
core::Result<std::vector<ResourceDailyDelta>> calculate_resource_daily_deltas(
    const NaturalResourceWorld &world, const generation::MacroGeography &geography,
    const generation::ClimateBiomes &climate, simulation::WorldSeason season)
{
    constexpr std::uint64_t ppm_scale = 1000000U;

    const auto season_index = static_cast<std::size_t>(season);
    if (season_index >= generation::climate_season_count)
        return core::Result<std::vector<ResourceDailyDelta>>::failure(
            {core::ErrorCode::invalid_argument, "Unknown season for natural resource cycle"});

    auto world_valid = world.validate();
    if (!world_valid)
        return core::Result<std::vector<ResourceDailyDelta>>::failure(world_valid.error());
    auto geography_valid = geography.validate();
    if (!geography_valid)
        return core::Result<std::vector<ResourceDailyDelta>>::failure(geography_valid.error());
    auto climate_valid = climate.validate();
    if (!climate_valid)
        return core::Result<std::vector<ResourceDailyDelta>>::failure(climate_valid.error());

    const auto climate_hash = climate.calculate_content_hash();
    if (!climate_hash)
        return core::Result<std::vector<ResourceDailyDelta>>::failure(climate_hash.error());
    if (world.world_id != geography.world_id.value || world.world_id != climate.world_id.value ||
        world.columns != geography.columns || world.rows != geography.rows ||
        world.columns != climate.columns || world.rows != climate.rows ||
        world.geography_hash != geography.content_hash() ||
        world.climate_hash != climate_hash.value() ||
        geography.samples.size() != climate.samples.size())
        return core::Result<std::vector<ResourceDailyDelta>>::failure(
            {core::ErrorCode::invalid_state,
             "Natural resource cycle inputs do not match the generated world artifacts"});

    std::vector<ResourceDailyDelta> deltas;
    deltas.reserve(world.stocks.size() / 8U + 1U);
    for (const auto &stock : world.stocks)
    {
        if (stock.sample_index >= geography.samples.size())
            return core::Result<std::vector<ResourceDailyDelta>>::failure(
                {core::ErrorCode::out_of_range,
                 "Resource stock sample is outside climate/geography artifacts"});

        const auto *definition = find_resource_type(stock.type);
        if (!definition || !active(*definition))
            return core::Result<std::vector<ResourceDailyDelta>>::failure(
                {core::ErrorCode::invalid_state,
                 "Natural cycle encountered an inactive resource type"});

        const auto &geo = geography.samples[stock.sample_index];
        const auto &climate_sample = climate.samples[stock.sample_index];
        std::uint64_t regeneration = 0U;
        std::uint64_t natural_loss = 0U;

        if (definition->canonical_id == "WATER_FRESH")
        {
            if (!geo.is_land || !climate_sample.is_land)
                return core::Result<std::vector<ResourceDailyDelta>>::failure(
                    {core::ErrorCode::invalid_state,
                     "Freshwater stock is assigned to a non-land sample"});

            const auto &regional_season = climate_sample.seasons[season_index];
            const auto precipitation_factor = resource_fresh_water_regeneration_rate_ppm *
                                              regional_season.precipitation_milli /
                                              generation::maximum_precipitation_milli;
            const auto moisture_factor = ppm_scale - regional_season.aridity_ppm;
            const auto regeneration_rate_ppm = precipitation_factor * moisture_factor / ppm_scale;
            const auto loss_rate_ppm = resource_fresh_water_natural_loss_rate_ppm *
                                       regional_season.aridity_ppm / ppm_scale;
            regeneration = stock.capacity_units * regeneration_rate_ppm / ppm_scale;
            natural_loss = stock.amount_units * loss_rate_ppm / ppm_scale;
        }
        else if (definition->canonical_id == "WATER_SALT")
        {
            if (geo.is_land || climate_sample.is_land)
                return core::Result<std::vector<ResourceDailyDelta>>::failure(
                    {core::ErrorCode::invalid_state,
                     "Saltwater stock is assigned to a land sample"});
            regeneration =
                stock.capacity_units * resource_salt_water_regeneration_rate_ppm / ppm_scale;
        }

        if (regeneration != 0U || natural_loss != 0U)
            deltas.push_back({stock.sample_index, stock.type, regeneration, 0U, natural_loss});
    }

    return core::Result<std::vector<ResourceDailyDelta>>::success(std::move(deltas));
}

core::Result<void> register_resource_daily_system(simulation::SimulationPipeline &p,
                                                  NaturalResourceWorld &w,
                                                  const simulation::WorldCalendar &calendar,
                                                  std::uint64_t ticks,
                                                  ResourceDailyDeltaProvider provider)
{
    if (!ticks || ticks != calendar.ticks_per_day() || !provider)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "calendar, ticks/day and provider required"});
    try
    {
        p.register_system(
            {"eldoria.resources.daily-cycle", simulation::TickPhase::world_state_transitions, 10},
            [&w, calendar, ticks, provider = std::move(provider)](const simulation::TickContext &c)
            {
                if (!c.target_tick || c.target_tick % ticks)
                    return simulation::PipelineOperationResult::success();
                const auto target_day = c.target_tick / ticks;
                if (target_day <= w.last_processed_day)
                    return simulation::PipelineOperationResult::success();
                while (w.last_processed_day < target_day)
                {
                    if (w.last_processed_day == UINT64_MAX)
                        return simulation::PipelineOperationResult::failure(
                            "Resource day counter overflow");
                    const auto next_day = w.last_processed_day + 1U;
                    if (next_day - 1U > UINT64_MAX / ticks)
                        return simulation::PipelineOperationResult::failure(
                            "Calendar tick multiplication overflow");
                    const auto day_start = core::time::WorldTick{(next_day - 1U) * ticks};
                    simulation::WorldSeason season;
                    try
                    {
                        season = calendar.date_at(day_start).season;
                    }
                    catch (const std::exception &e)
                    {
                        return simulation::PipelineOperationResult::failure(e.what());
                    }
                    auto deltas = provider(next_day, season);
                    if (!deltas)
                        return simulation::PipelineOperationResult::failure(deltas.error().message);
                    auto applied = apply_resource_daily_cycle(w, deltas.value(), next_day);
                    if (!applied)
                        return simulation::PipelineOperationResult::failure(
                            applied.error().message);
                }
                return simulation::PipelineOperationResult::success();
            });
    }
    catch (const std::exception &e)
    {
        return core::Result<void>::failure({core::ErrorCode::invalid_state, e.what()});
    }
    return core::Result<void>::success();
}
core::Result<void> register_resource_daily_system(simulation::SimulationPipeline &pipeline,
                                                  NaturalResourceWorld &world,
                                                  const simulation::WorldCalendar &calendar,
                                                  std::uint64_t ticks_per_day,
                                                  const generation::MacroGeography &geography,
                                                  const generation::ClimateBiomes &climate)
{
    return register_resource_daily_system(
        pipeline, world, calendar, ticks_per_day,
        [&world, &geography, &climate](std::uint64_t, simulation::WorldSeason season)
        { return calculate_resource_daily_deltas(world, geography, climate, season); });
}
std::string_view NaturalResourcesGenerationStage::id() const noexcept
{
    return "natural-resources";
}
std::span<const std::string_view> NaturalResourcesGenerationStage::dependencies() const noexcept
{
    static constexpr std::array<std::string_view, 2> required{"macro-geography", "climate-biomes"};
    return required;
}
core::Result<void>
NaturalResourcesGenerationStage::execute(generation::GenerationContext &context) const
{
    auto geography = context.output<generation::MacroGeography>("macro_geography");
    if (!geography)
        return core::Result<void>::failure(geography.error());
    auto climate = context.output<generation::ClimateBiomes>("climate_biomes");
    if (!climate)
        return core::Result<void>::failure(climate.error());
    auto generated = generate_natural_resources(context, geography.value().get(),
                                                climate.value().get(), configuration_);
    if (!generated)
        return core::Result<void>::failure(generated.error());
    return core::Result<void>::success();
}

} // namespace eldoria::resources