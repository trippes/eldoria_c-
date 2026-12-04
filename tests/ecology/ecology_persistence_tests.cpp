#include "eldoria/simulation/persistence/ecology_snapshot_participant.hpp"
#include <catch2/catch_test_macros.hpp>
using namespace eldoria::ecology;
using namespace eldoria::simulation::persistence;
TEST_CASE("Ecology persistence chunks round-trip canonical catalog and continuation state")
{
    SpeciesCatalog catalog{};
    PlantSpecies plant{};
    plant.id = PlantSpeciesId{11U};
    plant.biomass_capacity = 1000U;
    catalog.plants.push_back(plant);
    AnimalSpecies animal{};
    animal.id = AnimalSpeciesId{22U};
    animal.trophic_role = TrophicRole::herbivore;
    animal.plant_food_species.push_back(PlantSpeciesId{11U});
    catalog.animals.push_back(animal);
    catalog.canonical_hash = species_catalog_hash(catalog);
    EcologyState state{};
    state.macro_columns = 1U;
    state.macro_rows = 1U;
    state.last_processed_day = 47U;
    state.season_index = 2U;
    state.daily_accumulator_ticks = 123U;
    state.plants.push_back({0U, PlantSpeciesId{11U}, 400000U, 300000U, 400U, 19U, 7U, 600000U});
    state.populations.push_back(
        {PopulationId{99U}, 0U, AnimalSpeciesId{22U}, 7U, 12U, 42U, 3U, 4U, 5U});
    auto participants = create_ecology_snapshot_participants(catalog, state, 64U);
    REQUIRE(participants.size() > 1U);
    SnapshotParticipantRegistry registry;
    register_ecology_snapshot_factories(registry);
    auto saved = registry.capture(participants);
    SaveGame save{};
    save.calendar_definition_id = "eldoria.standard";
    save.participants = saved;
    const auto encoded = encode(save);
    const auto decoded = decode(encoded);
    REQUIRE(encode(decoded) == encoded);
    auto restored = registry.restore(decoded.participants);
    auto ecology = assemble_ecology_snapshot(restored);
    CHECK(ecology.species_catalog == catalog);
    CHECK(ecology.state == state);
}
TEST_CASE("Ecology persistence rejects malformed or incomplete chunk sets")
{
    SpeciesCatalog catalog{};
    PlantSpecies p{};
    p.id = PlantSpeciesId{1U};
    p.biomass_capacity = 1U;
    catalog.plants.push_back(p);
    AnimalSpecies a{};
    a.id = AnimalSpeciesId{2U};
    catalog.animals.push_back(a);
    catalog.canonical_hash = species_catalog_hash(catalog);
    EcologyState state{};
    state.macro_columns = 1U;
    state.macro_rows = 1U;
    auto participants = create_ecology_snapshot_participants(catalog, state, 32U);
    SnapshotParticipantRegistry registry;
    register_ecology_snapshot_factories(registry);
    auto saved = registry.capture(participants);
    saved.pop_back();
    auto restored = registry.restore(saved);
    CHECK_THROWS(assemble_ecology_snapshot(restored));
}
