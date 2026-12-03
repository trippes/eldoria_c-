#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/core/random/deterministic_rng.hpp"
#include "eldoria/generation/generation_config.hpp"
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>
namespace eldoria::generation {
/// Per-run state. Typed outputs are move-in, shared-lifetime artifacts; map
/// iteration order is never exposed as a generation input.
class GenerationContext final {
public:
    explicit GenerationContext(const GenerationConfiguration& configuration)
        : configuration_{configuration}, world_instance_{make_world_instance(configuration)} {}
    [[nodiscard]] const GenerationConfiguration& configuration() const noexcept { return configuration_; }
    [[nodiscard]] const world::WorldDefinition& world_definition() const noexcept { return configuration_.world_definition; }
    [[nodiscard]] const WorldInstance& world_instance() const noexcept { return world_instance_; }
    [[nodiscard]] core::Result<core::random::DeterministicRng> create_rng(std::string_view domain) const {
        const auto stream = configuration_.seed.derive_stream(domain);
        if (!stream) return core::Result<core::random::DeterministicRng>::failure(stream.error());
        return core::Result<core::random::DeterministicRng>::success(
            core::random::DeterministicRng{stream.value().seed, stream.value().stream_id});
    }
    template <typename T>
    [[nodiscard]] core::Result<void> put_output(std::string key, T value) {
        if (key.empty()) return core::Result<void>::failure({core::ErrorCode::invalid_argument, "Generation output key must not be empty"});
        Artifact artifact{std::make_shared<T>(std::move(value)), std::type_index{typeid(T)}};
        const auto [iterator, inserted] = outputs_.try_emplace(std::move(key), std::move(artifact));
        static_cast<void>(iterator);
        if (!inserted) return core::Result<void>::failure({core::ErrorCode::invalid_state, "Generation output key has already been written"});
        return core::Result<void>::success();
    }
    template <typename T>
    [[nodiscard]] core::Result<std::reference_wrapper<const T>> output(std::string_view key) const {
        const auto iterator = outputs_.find(std::string{key});
        if (iterator == outputs_.end())
            return core::Result<std::reference_wrapper<const T>>::failure({core::ErrorCode::not_found, "Generation output key was not found"});
        if (iterator->second.type != std::type_index{typeid(T)})
            return core::Result<std::reference_wrapper<const T>>::failure({core::ErrorCode::invalid_state, "Generation output type does not match the requested type"});
        const auto* value = static_cast<const T*>(iterator->second.value.get());
        return core::Result<std::reference_wrapper<const T>>::success(std::cref(*value));
    }
    void add_diagnostic(core::Diagnostic diagnostic) { diagnostics_.push_back(std::move(diagnostic)); }
    [[nodiscard]] const std::vector<core::Diagnostic>& diagnostics() const noexcept { return diagnostics_; }
private:
    struct Artifact final {
        std::shared_ptr<const void> value;
        std::type_index type;
    };
    GenerationConfiguration configuration_;
    WorldInstance world_instance_;
    std::unordered_map<std::string, Artifact> outputs_;
    std::vector<core::Diagnostic> diagnostics_;
};
} // namespace eldoria::generation
