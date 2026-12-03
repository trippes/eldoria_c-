#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/generation/generation_seed.hpp"
#include "eldoria/world/geography_records.hpp"
#include <cstdint>
#include <string>
namespace eldoria::generation {
struct GenerationVersion final {
    std::uint16_t major{1};
    std::uint16_t minor{0};
    std::uint16_t patch{0};
    [[nodiscard]] constexpr bool valid() const noexcept { return major != 0; }
    [[nodiscard]] friend constexpr bool operator==(const GenerationVersion&, const GenerationVersion&) noexcept = default;
};
inline constexpr std::uint32_t current_configuration_schema_version = 1;
/// Inputs for one generation run; World Definition remains a World Foundation type.
struct GenerationConfiguration final {
    GenerationSeed seed{0};
    world::WorldDefinition world_definition{};
    std::uint32_t configuration_schema_version{current_configuration_schema_version};
    std::string generator_id{"eldoria.default"};
    GenerationVersion generator_version{};
    [[nodiscard]] core::Result<void> validate() const {
        if (configuration_schema_version != current_configuration_schema_version)
            return core::Result<void>::failure({core::ErrorCode::unsupported, "Unsupported generation configuration schema version"});
        if (generator_id.empty())
            return core::Result<void>::failure({core::ErrorCode::invalid_argument, "Generator ID must not be empty"});
        if (!generator_version.valid())
            return core::Result<void>::failure({core::ErrorCode::invalid_argument, "Generator version must have a non-zero major version"});
        return world::validate_world_definition(world_definition);
    }
};
struct GenerationMetadata final {
    WorldSeed world_seed{0};
    std::uint32_t configuration_schema_version{current_configuration_schema_version};
    std::string generator_id;
    GenerationVersion generator_version{};
    std::string seed_derivation_version{GenerationSeed::derivation_version};
};
/// Output identity envelope only; terrain and live simulation state are not generated here.
struct WorldInstance final {
    world::WorldDefinition definition{};
    GenerationMetadata generation{};
};
[[nodiscard]] inline WorldInstance make_world_instance(const GenerationConfiguration& configuration) {
    return {configuration.world_definition, {
        configuration.seed.value(),
        configuration.configuration_schema_version,
        configuration.generator_id,
        configuration.generator_version,
        std::string{GenerationSeed::derivation_version}
    }};
}
} // namespace eldoria::generation
