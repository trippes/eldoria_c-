#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/core/strong_id.hpp"
#include "eldoria/ecology/ecology_state.hpp"
#include "eldoria/generation/climate_biomes.hpp"
#include "eldoria/generation/generation_stage.hpp"
#include "eldoria/generation/macro_geography.hpp"
#include "eldoria/simulation/simulation_pipeline.hpp"
#include "eldoria/simulation/world_calendar.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <string_view>
#include <vector>
namespace eldoria::resources
{
struct ResourceTypeTag final
{
};
using ResourceTypeId = core::StrongId<ResourceTypeTag>;
inline constexpr std::uint32_t resource_catalog_schema_version = 1U,
                               resource_world_schema_version = 3U, resource_catalog_major = 1U,
                               resource_catalog_minor = 0U, resource_catalog_patch = 0U,
                               resource_generator_version = 1U,
                               resource_distribution_config_version = 2U;
inline constexpr std::string_view resource_generator_identity =
    "eldoria.resources.natural-distribution";
inline constexpr std::string_view resource_rng_domain_prefix = "eldoria.resources.distribution.v1";
inline constexpr std::string_view resource_generation_output_key =
    "eldoria.resources.natural-world.v1";
/// Abstract gameplay rates in parts per million per world day; not physical coefficients.
inline constexpr std::uint32_t resource_fresh_water_regeneration_rate_ppm = 1000U;
inline constexpr std::uint32_t resource_fresh_water_natural_loss_rate_ppm = 500U;
inline constexpr std::uint32_t resource_salt_water_regeneration_rate_ppm = 1000U;
enum class ResourceCategory : std::uint8_t
{
    biological,
    water,
    construction_mineral,
    metal_ore,
    energy_chemical,
    gemstone
};
enum class ResourceAccessClass : std::uint8_t
{
    core_essential,
    progression,
    rare_strategic
};
enum class ResourceRenewability : std::uint8_t
{
    renewable,
    cyclic_environmental,
    non_renewable,
    slow_forming_nonrenewable_for_v1
};
enum class ResourceProviderStatus : std::uint8_t
{
    active_v1,
    blocked_missing_ecology_harvest_provider
};
struct ResourceTypeDefinition final
{
    ResourceTypeId id{};
    std::string_view canonical_id, display_name;
    ResourceCategory category{};
    ResourceAccessClass access_class{};
    ResourceRenewability renewability{};
    ResourceProviderStatus provider{};
    std::uint64_t capacity_units{};
    std::string_view stock_unit{}, suitability_rule_id{}, renewal_rule_id{}, natural_loss_rule_id{},
        consumption_channel{};
    std::uint32_t suitability_rule_version{1U}, renewal_rule_version{1U},
        natural_loss_rule_version{1U};
    std::uint16_t habitat_mask{0x0FFFU};
    bool requires_mountain{false};
    std::int32_t minimum_elevation{std::numeric_limits<std::int32_t>::min()};
    std::int32_t maximum_elevation{std::numeric_limits<std::int32_t>::max()};
    std::uint32_t base_presence_ppm{180000U}, minimum_density_ppm{10000U},
        maximum_density_ppm{500000U};
};
[[nodiscard]] const std::vector<ResourceTypeDefinition> &resource_catalog() noexcept;
[[nodiscard]] const ResourceTypeDefinition *find_resource_type(ResourceTypeId) noexcept;
[[nodiscard]] const ResourceTypeDefinition *find_resource_type(std::string_view) noexcept;
[[nodiscard]] std::uint64_t resource_catalog_canonical_hash() noexcept;
// Read-only aggregate derived from GY-07. This is not a ResourceStock and is never persisted
// or mutated by GY-08; EcologyState remains the sole authority for plant biomass.
struct EcologicalPlantBiomassAggregate final
{
    std::uint32_t sample_index{};
    std::uint64_t biomass_value{};
    [[nodiscard]] friend constexpr bool
    operator==(const EcologicalPlantBiomassAggregate &,
               const EcologicalPlantBiomassAggregate &) noexcept = default;
};
[[nodiscard]] core::Result<std::vector<EcologicalPlantBiomassAggregate>>
aggregate_ecological_plant_biomass(const ecology::EcologyState &);
enum class ResourceWorldProfile : std::uint8_t
{
    automatic,
    small_128x64,
    medium_512x256,
    large_2048x1024,
    custom
};
struct ResourceGenerationConfiguration final
{
    std::uint32_t schema_version{2U}, presence_threshold_ppm{180000U},
        minimum_potential_ppm{250000U};
    ResourceWorldProfile profile{ResourceWorldProfile::automatic};
    std::uint64_t minimum_core_reserve_units{1000U}, minimum_progression_reserve_units{500U};
    std::uint32_t minimum_accessible_deposit_count{1U};
};
struct ResourceStock final
{
    std::uint32_t sample_index{};
    ResourceTypeId type{};
    std::uint64_t amount_units{}, capacity_units{};
    std::uint32_t potential_ppm{};
    [[nodiscard]] friend constexpr bool operator==(const ResourceStock &,
                                                   const ResourceStock &) noexcept = default;
};
struct NaturalResourceWorld final
{
    std::uint32_t schema_version{resource_world_schema_version};
    std::uint64_t world_id{}, seed{};
    std::uint32_t columns{}, rows{}, catalog_schema_version{1U};
    std::uint64_t catalog_hash{};
    std::uint32_t generator_version{1U}, distribution_config_version{2U},
        presence_threshold_ppm{180000U}, minimum_potential_ppm{250000U};
    ResourceWorldProfile world_profile{ResourceWorldProfile::custom};
    std::uint64_t minimum_core_reserve_units{1000U}, minimum_progression_reserve_units{500U};
    std::uint32_t minimum_accessible_deposit_count{1U};
    std::uint64_t geography_hash{}, climate_hash{}, last_processed_day{}, ledger_sequence{},
        ledger_chain_hash{};
    std::vector<ResourceStock> stocks;
    std::uint64_t canonical_hash{}, snapshot_hash{}, metadata_hash{};
    [[nodiscard]] core::Result<void> validate() const;
    [[nodiscard]] std::uint64_t calculate_canonical_hash() const noexcept;
    [[nodiscard]] std::uint64_t calculate_snapshot_hash() const noexcept;
    [[nodiscard]] std::uint64_t calculate_metadata_hash() const noexcept;
    [[nodiscard]] core::Result<std::vector<std::byte>> canonical_bytes() const;
    [[nodiscard]] static core::Result<NaturalResourceWorld>
        from_canonical_bytes(std::span<const std::byte>);
};
[[nodiscard]] core::Result<void>
validate_resource_generation_configuration(const ResourceGenerationConfiguration &);
[[nodiscard]] core::Result<NaturalResourceWorld>
generate_natural_resources(generation::GenerationContext &, const generation::MacroGeography &,
                           const generation::ClimateBiomes &,
                           const ResourceGenerationConfiguration & = {});
struct ResourceDailyDelta final
{
    std::uint32_t sample_index{};
    ResourceTypeId type{};
    std::uint64_t regeneration_units{}, requested_extraction_units{}, natural_loss_units{};
};
struct ResourceDailyLedgerEntry final
{
    std::uint32_t sample_index{};
    ResourceTypeId type{};
    std::uint64_t start_units{}, regeneration_applied_units{}, capacity_overflow_units{},
        requested_extraction_units{}, actual_extraction_units{}, unfulfilled_demand_units{},
        natural_loss_applied_units{}, end_units{};
};
struct ResourceDailyLedger final
{
    std::vector<ResourceDailyLedgerEntry> entries;
    std::uint64_t completed_world_day{}, canonical_hash{};
};
[[nodiscard]] core::Result<ResourceDailyLedger>
apply_resource_daily_cycle(NaturalResourceWorld &, const std::vector<ResourceDailyDelta> &,
                           std::uint64_t completed_world_day = 0U);
using ResourceDailyDeltaProvider = std::function<core::Result<std::vector<ResourceDailyDelta>>(
    std::uint64_t, simulation::WorldSeason)>;

/// Produces deterministic, game-scale daily changes from existing regional climate data.
/// Climate indices are relative gameplay inputs, not physical weather measurements.
[[nodiscard]] core::Result<std::vector<ResourceDailyDelta>>
calculate_resource_daily_deltas(const NaturalResourceWorld &, const generation::MacroGeography &,
                                const generation::ClimateBiomes &, simulation::WorldSeason);

[[nodiscard]] core::Result<void> register_resource_daily_system(simulation::SimulationPipeline &,
                                                                NaturalResourceWorld &,
                                                                const simulation::WorldCalendar &,
                                                                std::uint64_t ticks_per_day,
                                                                ResourceDailyDeltaProvider);

/// The referenced world, geography and climate artifacts must outlive the pipeline.
[[nodiscard]] core::Result<void> register_resource_daily_system(simulation::SimulationPipeline &,
                                                                NaturalResourceWorld &,
                                                                const simulation::WorldCalendar &,
                                                                std::uint64_t ticks_per_day,
                                                                const generation::MacroGeography &,
                                                                const generation::ClimateBiomes &);
class NaturalResourcesGenerationStage final : public generation::GenerationStage
{
  public:
    explicit NaturalResourcesGenerationStage(ResourceGenerationConfiguration configuration = {})
        : configuration_{configuration}
    {
    }
    [[nodiscard]] std::string_view id() const noexcept override;
    [[nodiscard]] std::span<const std::string_view> dependencies() const noexcept override;
    [[nodiscard]] core::Result<void> execute(generation::GenerationContext &) const override;

  private:
    ResourceGenerationConfiguration configuration_{};
};
} // namespace eldoria::resources
