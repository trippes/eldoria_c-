#pragma once

#include "eldoria/core/error.hpp"
#include "eldoria/ecology/species_catalog.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/simulation/local_area_macro_association.hpp"
#include "eldoria/simulation/world_definition.hpp"
#include "eldoria/world/geography_records.hpp"

#include <cstdint>
#include <memory>

namespace eldoria::simulation
{

struct Gy09WorldContextInput final
{
    std::shared_ptr<const world::WorldDefinition> geography_world;
    std::shared_ptr<const WorldDefinition> simulation_world;
    std::shared_ptr<const generation::MacroGeography> macro_geography;
    std::shared_ptr<const generation::ClimateBiomes> climate_biomes;
    std::shared_ptr<const ecology::SpeciesCatalog> species_catalog;
    // Supplied by the composition root to avoid a simulation->resources dependency cycle.
    std::uint64_t resource_catalog_hash{0};
    std::shared_ptr<const LocalAreaMacroAssociation> association;
};

/// Immutable composition seam. WorldSession owns this context; mutable GY-07/GY-08
/// state remains in its existing authoritative snapshot participants.
class Gy09WorldContext final
{
  public:
    [[nodiscard]] static core::Result<std::shared_ptr<const Gy09WorldContext>>
    create(Gy09WorldContextInput input);

    [[nodiscard]] world::WorldId world_id() const noexcept
    {
        return geography_world_->id;
    }

    [[nodiscard]] const std::shared_ptr<const world::WorldDefinition> &
    geography_world() const noexcept
    {
        return geography_world_;
    }

    [[nodiscard]] const std::shared_ptr<const WorldDefinition> &simulation_world() const noexcept
    {
        return simulation_world_;
    }

    [[nodiscard]] const std::shared_ptr<const generation::MacroGeography> &
    macro_geography() const noexcept
    {
        return macro_geography_;
    }

    [[nodiscard]] const std::shared_ptr<const generation::ClimateBiomes> &
    climate_biomes() const noexcept
    {
        return climate_biomes_;
    }

    [[nodiscard]] const std::shared_ptr<const ecology::SpeciesCatalog> &
    species_catalog() const noexcept
    {
        return species_catalog_;
    }

    [[nodiscard]] std::uint64_t resource_catalog_hash() const noexcept
    {
        return resource_catalog_hash_;
    }

    [[nodiscard]] const std::shared_ptr<const LocalAreaMacroAssociation> &
    association() const noexcept
    {
        return association_;
    }

    [[nodiscard]] std::uint64_t composition_fingerprint() const noexcept
    {
        return composition_fingerprint_;
    }

  private:
    explicit Gy09WorldContext(Gy09WorldContextInput input, std::uint64_t composition_fingerprint);

    std::shared_ptr<const world::WorldDefinition> geography_world_;
    std::shared_ptr<const WorldDefinition> simulation_world_;
    std::shared_ptr<const generation::MacroGeography> macro_geography_;
    std::shared_ptr<const generation::ClimateBiomes> climate_biomes_;
    std::shared_ptr<const ecology::SpeciesCatalog> species_catalog_;
    std::uint64_t resource_catalog_hash_{0};
    std::shared_ptr<const LocalAreaMacroAssociation> association_;
    std::uint64_t composition_fingerprint_{0};
};

} // namespace eldoria::simulation
