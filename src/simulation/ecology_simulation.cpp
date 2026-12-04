#include "eldoria/simulation/ecology_simulation.hpp"
#include "eldoria/core/numeric/checked_arithmetic.hpp"
#include <algorithm>
#include <map>
#include <tuple>
namespace eldoria::simulation
{
namespace
{
using namespace eldoria::ecology;
constexpr std::uint64_t scale = ecology_scale;
using Key = std::pair<std::uint64_t, std::uint64_t>;
std::uint32_t normalized_temperature(const generation::SeasonalClimate &c) noexcept
{
    return static_cast<std::uint32_t>(std::clamp<std::int64_t>(
        (static_cast<std::int64_t>(c.temperature_milli) + 100000) * 5, 0, scale));
}
std::uint32_t fit(std::uint32_t value, std::uint32_t low, std::uint32_t high) noexcept
{
    if (value >= low && value <= high)
        return static_cast<std::uint32_t>(scale);
    const auto distance = value < low ? low - value : value - high;
    return distance >= scale / 2
               ? 0U
               : static_cast<std::uint32_t>(scale - static_cast<std::uint64_t>(distance) * 2U);
}
std::uint32_t plant_score(const PlantSpecies &s, const generation::ClimateBiomesSample &c,
                          std::uint8_t season) noexcept
{
    if (!c.is_land || season >= 4U)
        return 0U;
    const auto &climate = c.seasons[season];
    return (fit(normalized_temperature(climate), s.temperature_min_ppm, s.temperature_max_ppm) +
            fit(static_cast<std::uint32_t>(scale - climate.aridity_ppm), s.moisture_min_ppm,
                s.moisture_max_ppm)) /
           2U;
}
std::uint32_t animal_score(const AnimalSpecies &s, const generation::ClimateBiomesSample &c,
                           std::uint8_t season) noexcept
{
    if (!c.is_land || season >= 4U)
        return 0U;
    const auto bit = 1U << static_cast<std::uint8_t>(c.biome);
    if ((s.habitat_preference_mask & bit) == 0U)
        return 0U;
    const auto &climate = c.seasons[season];
    return (fit(normalized_temperature(climate), s.temperature_min_ppm, s.temperature_max_ppm) +
            fit(static_cast<std::uint32_t>(scale - climate.aridity_ppm), s.moisture_min_ppm,
                s.moisture_max_ppm)) /
           2U;
}
SuitabilityClass classify_score(std::uint32_t score) noexcept
{
    if (score < 200000U)
        return SuitabilityClass::unsuitable;
    if (score < 450000U)
        return SuitabilityClass::marginal;
    if (score < 750000U)
        return SuitabilityClass::suitable;
    return SuitabilityClass::optimal;
}
const PlantSpecies *find_plant(const SpeciesCatalog &c, PlantSpeciesId id)
{
    const auto it = std::find_if(c.plants.begin(), c.plants.end(),
                                 [id](const auto &value) { return value.id == id; });
    return it == c.plants.end() ? nullptr : &*it;
}
const AnimalSpecies *find_animal(const SpeciesCatalog &c, AnimalSpeciesId id)
{
    const auto it = std::find_if(c.animals.begin(), c.animals.end(),
                                 [id](const auto &value) { return value.id == id; });
    return it == c.animals.end() ? nullptr : &*it;
}
std::uint64_t stable_population_id(std::uint64_t seed, std::uint64_t cell,
                                   std::uint64_t species) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto value : {seed, cell, species})
        for (unsigned shift = 0; shift < 64U; shift += 8U)
        {
            hash ^= (value >> shift) & 0xffU;
            hash *= 1099511628211ULL;
        }
    return hash == 0U ? 1U : hash;
}
core::Result<void> refresh_season(EcologyState &state, const SpeciesCatalog &catalog,
                                  const generation::ClimateBiomes &climate, WorldSeason season,
                                  std::uint64_t day)
{
    const auto season_index = static_cast<std::uint8_t>(season);
    if (season_index > 3U)
        return core::Result<void>::failure({core::ErrorCode::out_of_range, "Season value invalid"});
    for (auto &community : state.plants)
    {
        if (community.sample_index >= climate.samples.size())
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Plant habitat sample outside climate artifact"});
        const auto *species = find_plant(catalog, community.species_id);
        if (!species)
            return core::Result<void>::failure(
                {core::ErrorCode::not_found, "Plant species missing during seasonal refresh"});
        const auto score =
            plant_score(*species, climate.samples[community.sample_index], season_index);
        community.habitat = {classify_score(score), score};
        community.stress_ppm = static_cast<std::uint32_t>(scale - score);
    }
    for (auto &population : state.populations)
    {
        if (population.sample_index >= climate.samples.size())
            return core::Result<void>::failure(
                {core::ErrorCode::out_of_range, "Animal habitat sample outside climate artifact"});
        const auto *species = find_animal(catalog, population.species_id);
        if (!species)
            return core::Result<void>::failure(
                {core::ErrorCode::not_found, "Animal species missing during seasonal refresh"});
        const auto score =
            animal_score(*species, climate.samples[population.sample_index], season_index);
        population.habitat = {classify_score(score), score};
        population.carrying_capacity = std::max<std::uint64_t>(
            1U, static_cast<std::uint64_t>(species->carrying_need_ppm) * score / scale);
    }
    state.season_index = season_index;
    state.last_season_transition_day = day;
    return core::Result<void>::success();
}
} // namespace
core::Result<void> advance_ecology_day(EcologyState &state, const SpeciesCatalog &catalog,
                                       const generation::MacroGeography &geography,
                                       const generation::ClimateBiomes &climate, std::uint64_t day,
                                       WorldSeason season)
{
    if (day != state.last_processed_day + 1U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Ecology days must be processed exactly once and sequentially"});
    const auto season_index = static_cast<std::uint8_t>(season);
    if (season_index > 3U || geography.columns != state.macro_columns ||
        geography.rows != state.macro_rows || geography.samples.size() != climate.samples.size() ||
        climate.columns != geography.columns || climate.rows != geography.rows ||
        geography.world_id != climate.world_id || geography.seed != catalog.world_seed ||
        climate.seed != geography.seed)
        return core::Result<void>::failure({core::ErrorCode::invalid_argument,
                                            "Ecology day inputs do not match its world artifacts"});
    auto climate_valid = climate.validate();
    if (!climate_valid)
        return climate_valid;
    auto state_valid = validate_ecology_state(state);
    if (!state_valid)
        return state_valid;
    EcologyState next = state;
    if (next.season_index != season_index)
    {
        const auto refreshed = refresh_season(next, catalog, climate, season, day);
        if (!refreshed)
            return refreshed;
    }
    for (auto &community : next.plants)
    {
        const auto *species = find_plant(catalog, community.species_id);
        if (!species)
            return core::Result<void>::failure(
                {core::ErrorCode::not_found, "Plant community references missing species"});
        const auto suitability = community.habitat.score_ppm;
        if (suitability < 200000U)
        {
            const auto loss = std::max<std::uint32_t>(1U, community.biomass / 20U);
            community.biomass = community.biomass > loss ? community.biomass - loss : 0U;
            community.stress_ppm = static_cast<std::uint32_t>(scale - suitability);
        }
        else if (community.biomass < species->biomass_capacity)
        {
            const auto numerator =
                static_cast<std::uint64_t>(species->biomass_capacity - community.biomass) *
                    species->growth_rate_ppm +
                community.growth_remainder;
            const auto increase = numerator / scale;
            community.growth_remainder = static_cast<std::uint32_t>(numerator % scale);
            community.biomass = static_cast<std::uint32_t>(
                std::min<std::uint64_t>(species->biomass_capacity, community.biomass + increase));
            community.stress_ppm = static_cast<std::uint32_t>(scale - suitability);
        }
        community.density_ppm = species->biomass_capacity == 0U
                                    ? 0U
                                    : static_cast<std::uint32_t>(std::min<std::uint64_t>(
                                          scale, static_cast<std::uint64_t>(community.biomass) *
                                                     scale / species->biomass_capacity));
        community.cover_ppm = community.density_ppm * 3U / 4U;
    }
    std::vector<std::size_t> order(next.populations.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::sort(order.begin(), order.end(),
              [&](auto a, auto b)
              {
                  const auto &x = next.populations[a];
                  const auto &y = next.populations[b];
                  return std::tuple{x.sample_index, x.species_id.value} <
                         std::tuple{y.sample_index, y.species_id.value};
              });
    std::map<std::uint64_t, std::pair<std::size_t, std::size_t>> cell_ranges;
    for (std::size_t begin = 0; begin < order.size();)
    {
        const auto cell = next.populations[order[begin]].sample_index;
        auto end = begin + 1U;
        while (end < order.size() && next.populations[order[end]].sample_index == cell)
            ++end;
        cell_ranges.emplace(cell, std::pair{begin, end});
        begin = end;
    }
    std::vector<std::uint32_t> starvation(next.populations.size(), 0U);
    for (const auto index : order)
    {
        auto &consumer = next.populations[index];
        if (consumer.count == 0U)
            continue;
        const auto *species = find_animal(catalog, consumer.species_id);
        if (!species)
            return core::Result<void>::failure(
                {core::ErrorCode::not_found, "Population references missing animal species"});
        std::uint64_t demand_base{}, demand_numerator{};
        if (!core::numeric::try_multiply(consumer.count,
                                         static_cast<std::uint64_t>(species->food_demand_ppm),
                                         demand_base) ||
            !core::numeric::try_add(demand_base,
                                    static_cast<std::uint64_t>(consumer.food_demand_remainder),
                                    demand_numerator))
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Food demand accumulator overflow"});
        auto demand = demand_numerator / scale;
        consumer.food_demand_remainder = demand_numerator % scale;
        const auto total_demand = demand;
        auto plant =
            std::lower_bound(next.plants.begin(), next.plants.end(), consumer.sample_index,
                             [](const auto &p, auto cell) { return p.sample_index < cell; });
        for (; demand > 0U && plant != next.plants.end() &&
               plant->sample_index == consumer.sample_index;
             ++plant)
        {
            if (std::find(species->plant_food_species.begin(), species->plant_food_species.end(),
                          plant->species_id) == species->plant_food_species.end())
                continue;
            const auto eaten = std::min<std::uint64_t>(demand, plant->biomass);
            plant->biomass -= static_cast<std::uint32_t>(eaten);
            demand -= eaten;
        }
        const auto cell_range = cell_ranges.find(consumer.sample_index);
        if (cell_range != cell_ranges.end())
            for (auto position = cell_range->second.first; position < cell_range->second.second;
                 ++position)
            {
                if (demand == 0U)
                    break;
                const auto prey_index = order[position];
                auto &prey = next.populations[prey_index];
                if (prey.sample_index != consumer.sample_index || prey_index == index ||
                    prey.count == 0U ||
                    std::find(species->prey_species.begin(), species->prey_species.end(),
                              prey.species_id) == species->prey_species.end())
                    continue;
                const auto eaten = std::min<std::uint64_t>(demand, prey.count);
                prey.count -= eaten;
                demand -= eaten;
            }
        if (total_demand > 0U)
            starvation[index] = static_cast<std::uint32_t>(
                std::min<std::uint64_t>(scale, demand * scale / total_demand));
    }
    for (std::size_t i = 0; i < next.populations.size(); ++i)
    {
        auto &population = next.populations[i];
        const auto *species = find_animal(catalog, population.species_id);
        if (!species)
            return core::Result<void>::failure(
                {core::ErrorCode::not_found, "Population references missing species"});
        std::uint64_t birth_base{}, birth_numerator{};
        if (!core::numeric::try_multiply(population.count,
                                         static_cast<std::uint64_t>(species->reproduction_rate_ppm),
                                         birth_base) ||
            !core::numeric::try_add(birth_base,
                                    static_cast<std::uint64_t>(population.reproduction_remainder),
                                    birth_numerator))
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Birth accumulator overflow"});
        const auto births = birth_numerator / scale;
        population.reproduction_remainder = static_cast<std::uint32_t>(birth_numerator % scale);
        const auto death_rate =
            std::min<std::uint64_t>(scale, species->mortality_rate_ppm + starvation[i] / 2U);
        std::uint64_t death_base{}, death_numerator{};
        if (!core::numeric::try_multiply(population.count, death_rate, death_base) ||
            !core::numeric::try_add(death_base,
                                    static_cast<std::uint64_t>(population.mortality_remainder),
                                    death_numerator))
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Mortality accumulator overflow"});
        const auto deaths = death_numerator / scale;
        population.mortality_remainder = static_cast<std::uint32_t>(death_numerator % scale);
        std::uint64_t grown{};
        if (!core::numeric::try_add(population.count, births, grown))
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Population birth count overflow"});
        grown = std::min(grown, population.carrying_capacity);
        population.count = grown > deaths ? grown - deaths : 0U;
    }
    const auto original_plants = next.plants.size();
    struct PlantTransfer
    {
        std::size_t source;
        Key target;
        std::uint32_t amount, suitability;
    };
    std::map<Key, std::size_t> plant_index;
    for (std::size_t i = 0; i < next.plants.size(); ++i)
        plant_index.emplace(Key{next.plants[i].sample_index, next.plants[i].species_id.value}, i);
    std::vector<std::uint32_t> plant_snapshot;
    plant_snapshot.reserve(original_plants);
    for (const auto &p : next.plants)
        plant_snapshot.push_back(p.biomass);
    std::map<Key, std::uint64_t> plant_incoming;
    std::vector<PlantTransfer> plant_transfers;
    for (std::size_t i = 0; i < original_plants; ++i)
    {
        auto &source = next.plants[i];
        const auto *species = find_plant(catalog, source.species_id);
        if (!species || species->spread_rate_ppm == 0U || plant_snapshot[i] == 0U)
            continue;
        const auto numerator =
            static_cast<std::uint64_t>(plant_snapshot[i]) * species->spread_rate_ppm +
            source.spread_remainder;
        auto seeds = numerator / scale;
        source.spread_remainder = static_cast<std::uint32_t>(numerator % scale);
        if (seeds == 0U)
            continue;
        const auto column = static_cast<std::uint32_t>(source.sample_index % geography.columns);
        const auto row = static_cast<std::uint32_t>(source.sample_index / geography.columns);
        const auto neighbors = generation::macro_sample_neighbors(geography, column, row);
        if (!neighbors)
            continue;
        for (const auto neighbor : neighbors.value())
        {
            if (!neighbor || !geography.samples[static_cast<std::size_t>(*neighbor)].is_land)
                continue;
            const auto suitability = plant_score(
                *species, climate.samples[static_cast<std::size_t>(*neighbor)], season_index);
            if (suitability < 450000U)
                continue;
            const Key key{*neighbor, species->id.value};
            const auto target = plant_index.find(key);
            const auto existing =
                target == plant_index.end() ? 0U : next.plants[target->second].biomass;
            const auto incoming = plant_incoming[key];
            const auto cap = species->biomass_capacity;
            const auto free = cap > existing + incoming ? cap - existing - incoming : 0U;
            const auto amount = static_cast<std::uint32_t>(std::min<std::uint64_t>(seeds, free));
            if (amount == 0U)
                continue;
            plant_incoming[key] += amount;
            plant_transfers.push_back({i, key, amount, suitability});
            break;
        }
    }
    for (const auto &transfer : plant_transfers)
        next.plants[transfer.source].biomass -= transfer.amount;
    for (const auto &transfer : plant_transfers)
    {
        const auto target = plant_index.find(transfer.target);
        if (target == plant_index.end())
        {
            const auto *species = find_plant(catalog, PlantSpeciesId{transfer.target.second});
            const auto density =
                species && species->biomass_capacity > 0U
                    ? static_cast<std::uint32_t>(static_cast<std::uint64_t>(transfer.amount) *
                                                 scale / species->biomass_capacity)
                    : 0U;
            next.plants.push_back(
                {static_cast<MacroSampleIndex>(transfer.target.first),
                 PlantSpeciesId{transfer.target.second}, density, density * 3U / 4U,
                 transfer.amount, 0U, 0U, static_cast<std::uint32_t>(scale - transfer.suitability),
                 HabitatSuitability{classify_score(transfer.suitability), transfer.suitability}});
            plant_index.emplace(transfer.target, next.plants.size() - 1U);
        }
        else
        {
            next.plants[target->second].biomass += transfer.amount;
            next.plants[target->second].habitat = {classify_score(transfer.suitability),
                                                   transfer.suitability};
        }
    }
    const auto original_populations = next.populations.size();
    std::vector<std::uint64_t> population_snapshot;
    population_snapshot.reserve(original_populations);
    for (const auto &p : next.populations)
        population_snapshot.push_back(p.count);
    struct AnimalTransfer
    {
        std::size_t source;
        Key target;
        std::uint64_t amount, capacity;
        std::uint32_t suitability;
    };
    std::map<Key, std::size_t> population_index;
    for (std::size_t i = 0; i < original_populations; ++i)
        population_index.emplace(
            Key{next.populations[i].sample_index, next.populations[i].species_id.value}, i);
    std::map<Key, std::uint64_t> animal_incoming;
    std::vector<AnimalTransfer> animal_transfers;
    for (std::size_t i = 0; i < original_populations; ++i)
    {
        auto &source = next.populations[i];
        const auto *species = find_animal(catalog, source.species_id);
        if (!species || species->spread_rate_ppm == 0U || population_snapshot[i] < 2U)
            continue;
        std::uint64_t spread_base{}, spread_numerator{};
        if (!core::numeric::try_multiply(population_snapshot[i],
                                         static_cast<std::uint64_t>(species->spread_rate_ppm),
                                         spread_base) ||
            !core::numeric::try_add(
                spread_base, static_cast<std::uint64_t>(source.spread_remainder), spread_numerator))
            return core::Result<void>::failure(
                {core::ErrorCode::overflow, "Migration accumulator overflow"});
        auto movers = spread_numerator / scale;
        source.spread_remainder = static_cast<std::uint32_t>(spread_numerator % scale);
        movers = std::min(movers, population_snapshot[i] - 1U);
        if (movers == 0U)
            continue;
        const auto column = static_cast<std::uint32_t>(source.sample_index % geography.columns);
        const auto row = static_cast<std::uint32_t>(source.sample_index / geography.columns);
        const auto neighbors = generation::macro_sample_neighbors(geography, column, row);
        if (!neighbors)
            continue;
        for (const auto neighbor : neighbors.value())
        {
            if (!neighbor || !geography.samples[static_cast<std::size_t>(*neighbor)].is_land)
                continue;
            const auto suitability = animal_score(
                *species, climate.samples[static_cast<std::size_t>(*neighbor)], season_index);
            if (suitability < 450000U)
                continue;
            const Key key{*neighbor, species->id.value};
            const auto existing = population_index.find(key);
            const auto base_capacity = std::max<std::uint64_t>(
                1U, static_cast<std::uint64_t>(species->carrying_need_ppm) * suitability / scale);
            const auto capacity = existing == population_index.end()
                                      ? base_capacity
                                      : next.populations[existing->second].carrying_capacity;
            const auto count =
                existing == population_index.end() ? 0U : next.populations[existing->second].count;
            const auto incoming = animal_incoming[key];
            const auto free = capacity > count + incoming ? capacity - count - incoming : 0U;
            const auto amount = std::min(movers, free);
            if (amount == 0U)
                continue;
            animal_incoming[key] += amount;
            animal_transfers.push_back({i, key, amount, capacity, suitability});
            break;
        }
    }
    for (const auto &transfer : animal_transfers)
        next.populations[transfer.source].count -= transfer.amount;
    for (const auto &transfer : animal_transfers)
    {
        const auto target = population_index.find(transfer.target);
        if (target == population_index.end())
        {
            next.populations.push_back(
                {PopulationId{stable_population_id(catalog.world_seed, transfer.target.first,
                                                   transfer.target.second)},
                 static_cast<MacroSampleIndex>(transfer.target.first),
                 AnimalSpeciesId{transfer.target.second}, transfer.amount, transfer.capacity, 0U,
                 0U, 0U, 0U,
                 HabitatSuitability{classify_score(transfer.suitability), transfer.suitability}});
            population_index.emplace(transfer.target, next.populations.size() - 1U);
        }
        else
        {
            next.populations[target->second].count += transfer.amount;
            next.populations[target->second].habitat = {classify_score(transfer.suitability),
                                                        transfer.suitability};
        }
    }
    next.plants.erase(std::remove_if(next.plants.begin(), next.plants.end(),
                                     [](const auto &p) { return p.biomass == 0U; }),
                      next.plants.end());
    for (auto &p : next.plants)
    {
        const auto *species = find_plant(catalog, p.species_id);
        if (species && species->biomass_capacity > 0U)
        {
            p.density_ppm = static_cast<std::uint32_t>(std::min<std::uint64_t>(
                scale, static_cast<std::uint64_t>(p.biomass) * scale / species->biomass_capacity));
            p.cover_ppm = p.density_ppm * 3U / 4U;
        }
    }
    next.populations.erase(std::remove_if(next.populations.begin(), next.populations.end(),
                                          [](const auto &p) { return p.count == 0U; }),
                           next.populations.end());
    std::sort(next.plants.begin(), next.plants.end(),
              [](const auto &a, const auto &b)
              {
                  return std::tuple{a.sample_index, a.species_id.value} <
                         std::tuple{b.sample_index, b.species_id.value};
              });
    std::sort(next.populations.begin(), next.populations.end(),
              [](const auto &a, const auto &b) { return a.id.value < b.id.value; });
    next.last_processed_day = day;
    next.daily_accumulator_ticks = 0U;
    next.seasonal_accumulator_ticks = 0U;
    next.season_index = season_index;
    auto final_valid = validate_ecology_state(next);
    if (!final_valid)
        return final_valid;
    state = std::move(next);
    return core::Result<void>::success();
}
core::Result<void> register_ecology_daily_system(SimulationPipeline &pipeline,
                                                 ecology::EcologyState &state,
                                                 const ecology::SpeciesCatalog &catalog,
                                                 const generation::MacroGeography &geography,
                                                 const generation::ClimateBiomes &climate,
                                                 const WorldCalendar &calendar,
                                                 std::uint64_t ticks_per_day)
{
    if (ticks_per_day == 0U)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument, "Ticks per day must be positive"});
    try
    {
        pipeline.register_system(
            {"eldoria.ecology.daily", TickPhase::world_state_transitions, 0},
            [&state, &catalog, &geography, &climate, &calendar,
             ticks_per_day](const TickContext &context)
            {
                if (context.target_tick == 0U || context.target_tick % ticks_per_day != 0U)
                    return PipelineOperationResult::success();
                const auto day = context.target_tick / ticks_per_day;
                if (day <= state.last_processed_day)
                    return PipelineOperationResult::success();
                const auto date = calendar.date_at(context.target_tick);
                const auto result =
                    advance_ecology_day(state, catalog, geography, climate, day, date.season);
                return result ? PipelineOperationResult::success()
                              : PipelineOperationResult::failure(result.error().message);
            });
    }
    catch (const std::exception &error)
    {
        return core::Result<void>::failure({core::ErrorCode::invalid_state, error.what()});
    }
    return core::Result<void>::success();
}
} // namespace eldoria::simulationstd::uint64_t stable_population_id(std::uint64_t seed,
  // std::uint64_t cell,
                                   std::uint64_t species) noexcept
                                   {
                                       std::uint64_t hash = 14695981039346656037ULL;
                                       for (const auto value : {seed, cell, species})
                                           for (unsigned shift = 0; shift < 64U; shift += 8U)
                                           {
                                               hash ^= (value >> shift) & 0xffU;
                                               hash *= 1099511628211ULL;
                                           }
                                       return hash == 0U ? 1U : hash;
                                   }
                                   core::Result<void>
                                   refresh_season(EcologyState &state,
                                                  const SpeciesCatalog &catalog,
                                                  const generation::ClimateBiomes &climate,
                                                  std::uint8_t season, std::uint64_t day)
                                   {
                                       for (auto &community : state.plants)
                                       {
                                           if (community.sample_index >= climate.samples.size())
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::out_of_range,
                                                    "Plant habitat sample outside climate "
                                                    "artifact"});
                                           const auto *species =
                                               find_plant(catalog, community.species_id);
                                           if (!species)
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::not_found,
                                                    "Plant species missing during seasonal "
                                                    "refresh"});
                                           const auto score = plant_score(
                                               *species, climate.samples[community.sample_index],
                                               season);
                                           community.habitat = {classify_score(score), score};
                                           community.stress_ppm =
                                               static_cast<std::uint32_t>(scale - score);
                                       }
                                       for (auto &population : state.populations)
                                       {
                                           if (population.sample_index >= climate.samples.size())
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::out_of_range,
                                                    "Animal habitat sample outside climate "
                                                    "artifact"});
                                           const auto *species =
                                               find_animal(catalog, population.species_id);
                                           if (!species)
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::not_found,
                                                    "Animal species missing during seasonal "
                                                    "refresh"});
                                           const auto score = animal_score(
                                               *species, climate.samples[population.sample_index],
                                               season);
                                           population.habitat = {classify_score(score), score};
                                           population.carrying_capacity = std::max<std::uint64_t>(
                                               1U, static_cast<std::uint64_t>(
                                                       species->carrying_need_ppm) *
                                                       score / scale);
                                       }
                                       state.season_index = season;
                                       state.last_season_transition_day = day;
                                       return core::Result<void>::success();
                                   }
                                   } // namespace
                                   core::Result<void>
                                   advance_ecology_day(EcologyState &state,
                                                       const SpeciesCatalog &catalog,
                                                       const generation::MacroGeography &geography,
                                                       const generation::ClimateBiomes &climate,
                                                       std::uint64_t day, WorldSeason season)
                                   {
                                       if (day != state.last_processed_day + 1U)
                                           return core::Result<void>::failure(
                                               {core::ErrorCode::invalid_state,
                                                "Ecology days must be processed exactly once and "
                                                "sequentially"});
                                       const auto season_index = static_cast<std::uint8_t>(season);
                                       if (season_index > 3U ||
                                           geography.columns != state.macro_columns ||
                                           geography.rows != state.macro_rows ||
                                           geography.samples.size() != climate.samples.size() ||
                                           climate.columns != geography.columns ||
                                           climate.rows != geography.rows ||
                                           geography.world_id != climate.world_id ||
                                           geography.seed != catalog.world_seed ||
                                           climate.seed != geography.seed)
                                           return core::Result<void>::failure(
                                               {core::ErrorCode::invalid_argument,
                                                "Ecology day inputs do not match its world "
                                                "artifacts"});
                                       const auto climate_valid = climate.validate();
                                       if (!climate_valid)
                                           return climate_valid;
                                       const auto state_valid = validate_ecology_state(state);
                                       if (!state_valid)
                                           return state_valid;
                                       EcologyState next = state;
                                       if (next.season_index != season_index)
                                       {
                                           const auto refreshed = refresh_season(
                                               next, catalog, climate, season_index, day);
                                           if (!refreshed)
                                               return refreshed;
                                       }
                                       for (auto &community : next.plants)
                                       {
                                           const auto *species =
                                               find_plant(catalog, community.species_id);
                                           if (!species)
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::not_found,
                                                    "Plant community references missing species"});
                                           const auto suitability = community.habitat.score_ppm;
                                           if (suitability < 200000U)
                                           {
                                               const auto loss = std::max<std::uint32_t>(
                                                   1U, community.biomass / 20U);
                                               community.biomass = community.biomass > loss
                                                                       ? community.biomass - loss
                                                                       : 0U;
                                               community.stress_ppm =
                                                   static_cast<std::uint32_t>(scale - suitability);
                                           }
                                           else if (community.biomass < species->biomass_capacity)
                                           {
                                               const auto numerator =
                                                   static_cast<std::uint64_t>(
                                                       species->biomass_capacity -
                                                       community.biomass) *
                                                       species->growth_rate_ppm +
                                                   community.growth_remainder;
                                               const auto increase = numerator / scale;
                                               community.growth_remainder =
                                                   static_cast<std::uint32_t>(numerator % scale);
                                               community.biomass = static_cast<std::uint32_t>(
                                                   std::min<std::uint64_t>(
                                                       species->biomass_capacity,
                                                       community.biomass + increase));
                                               community.stress_ppm =
                                                   static_cast<std::uint32_t>(scale - suitability);
                                           }
                                           community.density_ppm =
                                               species->biomass_capacity == 0U
                                                   ? 0U
                                                   : static_cast<std::uint32_t>(
                                                         std::min<std::uint64_t>(
                                                             scale, static_cast<std::uint64_t>(
                                                                        community.biomass) *
                                                                        scale /
                                                                        species->biomass_capacity));
                                           community.cover_ppm = community.density_ppm * 3U / 4U;
                                       }
                                       std::vector<std::size_t> order(next.populations.size());
                                       for (std::size_t i = 0; i < order.size(); ++i)
                                           order[i] = i;
                                       std::sort(order.begin(), order.end(),
                                                 [&](auto a, auto b)
                                                 {
                                                     const auto &x = next.populations[a];
                                                     const auto &y = next.populations[b];
                                                     return std::tuple{x.sample_index,
                                                                       x.species_id.value} <
                                                            std::tuple{y.sample_index,
                                                                       y.species_id.value};
                                                 });
                                       std::map<std::uint64_t, std::pair<std::size_t, std::size_t>>
                                           cell_ranges;
                                       for (std::size_t begin = 0; begin < order.size();)
                                       {
                                           const auto cell =
                                               next.populations[order[begin]].sample_index;
                                           auto end = begin + 1U;
                                           while (end < order.size() &&
                                                  next.populations[order[end]].sample_index == cell)
                                               ++end;
                                           cell_ranges.emplace(cell, std::pair{begin, end});
                                           begin = end;
                                       }
                                       std::vector<std::uint32_t> starvation(
                                           next.populations.size(), 0U);
                                       for (const auto index : order)
                                       {
                                           auto &consumer = next.populations[index];
                                           if (consumer.count == 0U)
                                               continue;
                                           const auto *species =
                                               find_animal(catalog, consumer.species_id);
                                           if (!species)
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::not_found,
                                                    "Population references missing animal "
                                                    "species"});
                                           std::uint64_t demand_base{}, demand_numerator{};
                                           if (!core::numeric::try_multiply(
                                                   consumer.count,
                                                   static_cast<std::uint64_t>(
                                                       species->food_demand_ppm),
                                                   demand_base) ||
                                               !core::numeric::try_add(
                                                   demand_base,
                                                   static_cast<std::uint64_t>(
                                                       consumer.food_demand_remainder),
                                                   demand_numerator))
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::overflow,
                                                    "Food demand accumulator overflow"});
                                           auto demand = demand_numerator / scale;
                                           consumer.food_demand_remainder =
                                               demand_numerator % scale;
                                           const auto total_demand = demand;
                                           auto plant = std::lower_bound(
                                               next.plants.begin(), next.plants.end(),
                                               consumer.sample_index, [](const auto &p, auto cell)
                                               { return p.sample_index < cell; });
                                           for (; demand > 0U && plant != next.plants.end() &&
                                                  plant->sample_index == consumer.sample_index;
                                                ++plant)
                                           {
                                               if (std::find(species->plant_food_species.begin(),
                                                             species->plant_food_species.end(),
                                                             plant->species_id) ==
                                                   species->plant_food_species.end())
                                                   continue;
                                               const auto eaten =
                                                   std::min<std::uint64_t>(demand, plant->biomass);
                                               plant->biomass -= static_cast<std::uint32_t>(eaten);
                                               demand -= eaten;
                                           }
                                           const auto cell_range =
                                               cell_ranges.find(consumer.sample_index);
                                           if (cell_range != cell_ranges.end())
                                               for (auto position = cell_range->second.first;
                                                    position < cell_range->second.second;
                                                    ++position)
                                               {
                                                   if (demand == 0U)
                                                       break;
                                                   const auto prey_index = order[position];
                                                   auto &prey = next.populations[prey_index];
                                                   if (prey.sample_index != consumer.sample_index ||
                                                       prey_index == index || prey.count == 0U ||
                                                       std::find(species->prey_species.begin(),
                                                                 species->prey_species.end(),
                                                                 prey.species_id) ==
                                                           species->prey_species.end())
                                                       continue;
                                                   const auto eaten =
                                                       std::min<std::uint64_t>(demand, prey.count);
                                                   prey.count -= eaten;
                                                   demand -= eaten;
                                               }
                                           if (total_demand > 0U)
                                               starvation[index] = static_cast<std::uint32_t>(
                                                   std::min<std::uint64_t>(
                                                       scale, demand * scale / total_demand));
                                       }
                                       for (std::size_t i = 0; i < next.populations.size(); ++i)
                                       {
                                           auto &population = next.populations[i];
                                           const auto *species =
                                               find_animal(catalog, population.species_id);
                                           if (!species)
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::not_found,
                                                    "Population references missing species"});
                                           std::uint64_t birth_base{}, birth_numerator{};
                                           if (!core::numeric::try_multiply(
                                                   population.count,
                                                   static_cast<std::uint64_t>(
                                                       species->reproduction_rate_ppm),
                                                   birth_base) ||
                                               !core::numeric::try_add(
                                                   birth_base,
                                                   static_cast<std::uint64_t>(
                                                       population.reproduction_remainder),
                                                   birth_numerator))
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::overflow,
                                                    "Birth accumulator overflow"});
                                           const auto births = birth_numerator / scale;
                                           population.reproduction_remainder =
                                               static_cast<std::uint32_t>(birth_numerator % scale);
                                           const auto death_rate = std::min<std::uint64_t>(
                                               scale,
                                               species->mortality_rate_ppm + starvation[i] / 2U);
                                           std::uint64_t death_base{}, death_numerator{};
                                           if (!core::numeric::try_multiply(
                                                   population.count, death_rate, death_base) ||
                                               !core::numeric::try_add(
                                                   death_base,
                                                   static_cast<std::uint64_t>(
                                                       population.mortality_remainder),
                                                   death_numerator))
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::overflow,
                                                    "Mortality accumulator overflow"});
                                           const auto deaths = death_numerator / scale;
                                           population.mortality_remainder =
                                               static_cast<std::uint32_t>(death_numerator % scale);
                                           std::uint64_t grown{};
                                           if (!core::numeric::try_add(population.count, births,
                                                                       grown))
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::overflow,
                                                    "Population birth count overflow"});
                                           grown = std::min(grown, population.carrying_capacity);
                                           population.count = grown > deaths ? grown - deaths : 0U;
                                       }
                                       const auto original_plants = next.plants.size();
                                       struct PlantTransfer
                                       {
                                           std::size_t source;
                                           Key target;
                                           std::uint32_t amount, suitability;
                                       };
                                       std::map<Key, std::size_t> plant_index;
                                       for (std::size_t i = 0; i < next.plants.size(); ++i)
                                           plant_index.emplace(Key{next.plants[i].sample_index,
                                                                   next.plants[i].species_id.value},
                                                               i);
                                       std::vector<std::uint32_t> plant_snapshot;
                                       plant_snapshot.reserve(original_plants);
                                       for (const auto &p : next.plants)
                                           plant_snapshot.push_back(p.biomass);
                                       std::map<Key, std::uint64_t> plant_incoming;
                                       std::vector<PlantTransfer> plant_transfers;
                                       for (std::size_t i = 0; i < original_plants; ++i)
                                       {
                                           auto &source = next.plants[i];
                                           const auto *species =
                                               find_plant(catalog, source.species_id);
                                           if (!species || species->spread_rate_ppm == 0U ||
                                               plant_snapshot[i] == 0U)
                                               continue;
                                           const auto numerator =
                                               static_cast<std::uint64_t>(plant_snapshot[i]) *
                                                   species->spread_rate_ppm +
                                               source.spread_remainder;
                                           auto seeds = numerator / scale;
                                           source.spread_remainder =
                                               static_cast<std::uint32_t>(numerator % scale);
                                           if (seeds == 0U)
                                               continue;
                                           const auto column = static_cast<std::uint32_t>(
                                               source.sample_index % geography.columns);
                                           const auto row = static_cast<std::uint32_t>(
                                               source.sample_index / geography.columns);
                                           const auto neighbors =
                                               generation::macro_sample_neighbors(geography, column,
                                                                                  row);
                                           if (!neighbors)
                                               continue;
                                           for (const auto neighbor : neighbors.value())
                                           {
                                               if (!neighbor ||
                                                   !geography
                                                        .samples[static_cast<std::size_t>(
                                                            *neighbor)]
                                                        .is_land)
                                                   continue;
                                               const auto suitability = plant_score(
                                                   *species,
                                                   climate.samples[static_cast<std::size_t>(
                                                       *neighbor)],
                                                   season_index);
                                               if (suitability < 450000U)
                                                   continue;
                                               const Key key{*neighbor, species->id.value};
                                               const auto target = plant_index.find(key);
                                               const auto existing =
                                                   target == plant_index.end()
                                                       ? 0U
                                                       : next.plants[target->second].biomass;
                                               const auto incoming = plant_incoming[key];
                                               const auto cap = species->biomass_capacity;
                                               const auto free = cap > existing + incoming
                                                                     ? cap - existing - incoming
                                                                     : 0U;
                                               const auto amount = static_cast<std::uint32_t>(
                                                   std::min<std::uint64_t>(seeds, free));
                                               if (amount == 0U)
                                                   continue;
                                               plant_incoming[key] += amount;
                                               plant_transfers.push_back(
                                                   {i, key, amount, suitability});
                                               break;
                                           }
                                       }
                                       for (const auto &transfer : plant_transfers)
                                           next.plants[transfer.source].biomass -= transfer.amount;
                                       for (const auto &transfer : plant_transfers)
                                       {
                                           const auto target = plant_index.find(transfer.target);
                                           if (target == plant_index.end())
                                           {
                                               const auto *species = find_plant(
                                                   catalog, PlantSpeciesId{transfer.target.second});
                                               const auto density =
                                                   species && species->biomass_capacity > 0U
                                                       ? static_cast<std::uint32_t>(
                                                             static_cast<std::uint64_t>(
                                                                 transfer.amount) *
                                                             scale / species->biomass_capacity)
                                                       : 0U;
                                               next.plants.push_back(
                                                   {transfer.target.first,
                                                    PlantSpeciesId{transfer.target.second}, density,
                                                    density * 3U / 4U, transfer.amount, 0U, 0U,
                                                    static_cast<std::uint32_t>(
                                                        scale - transfer.suitability),
                                                    HabitatSuitability{
                                                        classify_score(transfer.suitability),
                                                        transfer.suitability}});
                                               plant_index.emplace(transfer.target,
                                                                   next.plants.size() - 1U);
                                           }
                                           else
                                           {
                                               next.plants[target->second].biomass +=
                                                   transfer.amount;
                                               next.plants[target->second].habitat = {
                                                   classify_score(transfer.suitability),
                                                   transfer.suitability};
                                           }
                                       }
                                       const auto original_populations = next.populations.size();
                                       std::vector<std::uint64_t> population_snapshot;
                                       population_snapshot.reserve(original_populations);
                                       for (const auto &p : next.populations)
                                           population_snapshot.push_back(p.count);
                                       struct AnimalTransfer
                                       {
                                           std::size_t source;
                                           Key target;
                                           std::uint64_t amount, capacity;
                                           std::uint32_t suitability;
                                       };
                                       std::map<Key, std::size_t> population_index;
                                       for (std::size_t i = 0; i < original_populations; ++i)
                                           population_index.emplace(
                                               Key{next.populations[i].sample_index,
                                                   next.populations[i].species_id.value},
                                               i);
                                       std::map<Key, std::uint64_t> animal_incoming;
                                       std::vector<AnimalTransfer> animal_transfers;
                                       for (std::size_t i = 0; i < original_populations; ++i)
                                       {
                                           auto &source = next.populations[i];
                                           const auto *species =
                                               find_animal(catalog, source.species_id);
                                           if (!species || species->spread_rate_ppm == 0U ||
                                               population_snapshot[i] < 2U)
                                               continue;
                                           std::uint64_t spread_base{}, spread_numerator{};
                                           if (!core::numeric::try_multiply(
                                                   population_snapshot[i],
                                                   static_cast<std::uint64_t>(
                                                       species->spread_rate_ppm),
                                                   spread_base) ||
                                               !core::numeric::try_add(spread_base,
                                                                       static_cast<std::uint64_t>(
                                                                           source.spread_remainder),
                                                                       spread_numerator))
                                               return core::Result<void>::failure(
                                                   {core::ErrorCode::overflow,
                                                    "Migration accumulator overflow"});
                                           auto movers = spread_numerator / scale;
                                           source.spread_remainder =
                                               static_cast<std::uint32_t>(spread_numerator % scale);
                                           movers = std::min(movers, population_snapshot[i] - 1U);
                                           if (movers == 0U)
                                               continue;
                                           const auto column = static_cast<std::uint32_t>(
                                               source.sample_index % geography.columns);
                                           const auto row = static_cast<std::uint32_t>(
                                               source.sample_index / geography.columns);
                                           const auto neighbors =
                                               generation::macro_sample_neighbors(geography, column,
                                                                                  row);
                                           if (!neighbors)
                                               continue;
                                           for (const auto neighbor : neighbors.value())
                                           {
                                               if (!neighbor ||
                                                   !geography
                                                        .samples[static_cast<std::size_t>(
                                                            *neighbor)]
                                                        .is_land)
                                                   continue;
                                               const auto suitability = animal_score(
                                                   *species,
                                                   climate.samples[static_cast<std::size_t>(
                                                       *neighbor)],
                                                   season_index);
                                               if (suitability < 450000U)
                                                   continue;
                                               const Key key{*neighbor, species->id.value};
                                               const auto existing = population_index.find(key);
                                               const auto base_capacity = std::max<std::uint64_t>(
                                                   1U, static_cast<std::uint64_t>(
                                                           species->carrying_need_ppm) *
                                                           suitability / scale);
                                               const auto capacity =
                                                   existing == population_index.end()
                                                       ? base_capacity
                                                       : next.populations[existing->second]
                                                             .carrying_capacity;
                                               const auto count =
                                                   existing == population_index.end()
                                                       ? 0U
                                                       : next.populations[existing->second].count;
                                               const auto incoming = animal_incoming[key];
                                               const auto free = capacity > count + incoming
                                                                     ? capacity - count - incoming
                                                                     : 0U;
                                               const auto amount = std::min(movers, free);
                                               if (amount == 0U)
                                                   continue;
                                               animal_incoming[key] += amount;
                                               animal_transfers.push_back(
                                                   {i, key, amount, capacity, suitability});
                                               break;
                                           }
                                       }
                                       for (const auto &transfer : animal_transfers)
                                           next.populations[transfer.source].count -=
                                               transfer.amount;
                                       for (const auto &transfer : animal_transfers)
                                       {
                                           const auto target =
                                               population_index.find(transfer.target);
                                           if (target == population_index.end())
                                           {
                                               next.populations.push_back(
                                                   {PopulationId{stable_population_id(
                                                        catalog.world_seed, transfer.target.first,
                                                        transfer.target.second)},
                                                    transfer.target.first,
                                                    AnimalSpeciesId{transfer.target.second},
                                                    transfer.amount, transfer.capacity, 0U, 0U, 0U,
                                                    0U,
                                                    HabitatSuitability{
                                                        classify_score(transfer.suitability),
                                                        transfer.suitability}});
                                               population_index.emplace(
                                                   transfer.target, next.populations.size() - 1U);
                                           }
                                           else
                                           {
                                               next.populations[target->second].count +=
                                                   transfer.amount;
                                               next.populations[target->second].habitat = {
                                                   classify_score(transfer.suitability),
                                                   transfer.suitability};
                                           }
                                       }
                                       next.plants.erase(
                                           std::remove_if(next.plants.begin(), next.plants.end(),
                                                          [](const auto &p)
                                                          { return p.biomass == 0U; }),
                                           next.plants.end());
                                       for (auto &p : next.plants)
                                       {
                                           const auto *species = find_plant(catalog, p.species_id);
                                           if (species && species->biomass_capacity > 0U)
                                           {
                                               p.density_ppm = static_cast<std::uint32_t>(
                                                   std::min<std::uint64_t>(
                                                       scale,
                                                       static_cast<std::uint64_t>(p.biomass) *
                                                           scale / species->biomass_capacity));
                                               p.cover_ppm = p.density_ppm * 3U / 4U;
                                           }
                                       }
                                       next.populations.erase(
                                           std::remove_if(next.populations.begin(),
                                                          next.populations.end(), [](const auto &p)
                                                          { return p.count == 0U; }),
                                           next.populations.end());
                                       std::sort(next.plants.begin(), next.plants.end(),
                                                 [](const auto &a, const auto &b)
                                                 {
                                                     return std::tuple{a.sample_index,
                                                                       a.species_id.value} <
                                                            std::tuple{b.sample_index,
                                                                       b.species_id.value};
                                                 });
                                       std::sort(next.populations.begin(), next.populations.end(),
                                                 [](const auto &a, const auto &b)
                                                 { return a.id.value < b.id.value; });
                                       next.last_processed_day = day;
                                       next.daily_accumulator_ticks = 0U;
                                       next.seasonal_accumulator_ticks = 0U;
                                       next.season_index = season_index;
                                       const auto final_valid = validate_ecology_state(next);
                                       if (!final_valid)
                                           return final_valid;
                                       state = std::move(next);
                                       return core::Result<void>::success();
                                   }
                                   core::Result<void> register_ecology_daily_system(
                                       SimulationPipeline &pipeline, ecology::EcologyState &state,
                                       const ecology::SpeciesCatalog &catalog,
                                       const generation::MacroGeography &geography,
                                       const generation::ClimateBiomes &climate,
                                       const WorldCalendar &calendar, std::uint64_t ticks_per_day)
                                   {
                                       if (ticks_per_day == 0U)
                                           return core::Result<void>::failure(
                                               {core::ErrorCode::invalid_argument,
                                                "Ticks per day must be positive"});
                                       try
                                       {
                                           pipeline.register_system(
                                               {"eldoria.ecology.daily",
                                                TickPhase::world_state_transitions, 0},
                                               [&state, &catalog, &geography, &climate, &calendar,
                                                ticks_per_day](const TickContext &context)
                                               {
                                                   if (context.target_tick == 0U ||
                                                       context.target_tick % ticks_per_day != 0U)
                                                       return PipelineOperationResult::success();
                                                   const auto day =
                                                       context.target_tick / ticks_per_day;
                                                   if (day <= state.last_processed_day)
                                                       return PipelineOperationResult::success();
                                                   const auto date =
                                                       calendar.date_at(context.target_tick);
                                                   const auto result = advance_ecology_day(
                                                       state, catalog, geography, climate, day,
                                                       date.season);
                                                   return result
                                                              ? PipelineOperationResult::success()
                                                              : PipelineOperationResult::failure(
                                                                    result.error().message);
                                               });
                                       }
                                       catch (const std::exception &error)
                                       {
                                           return core::Result<void>::failure(
                                               {core::ErrorCode::invalid_state, error.what()});
                                       }
                                       return core::Result<void>::success();
                                   }
                                   } // namespace eldoria::simulation
