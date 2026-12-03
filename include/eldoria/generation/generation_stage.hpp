#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/generation/generation_context.hpp"
#include <span>
#include <string_view>
namespace eldoria::generation {
/// Stable identity, explicit prerequisites and controlled execution contract.
class GenerationStage {
public:
    virtual ~GenerationStage() = default;
    [[nodiscard]] virtual std::string_view id() const noexcept = 0;
    [[nodiscard]] virtual std::span<const std::string_view> dependencies() const noexcept = 0;
    [[nodiscard]] virtual core::Result<void> execute(GenerationContext& context) const = 0;
};
} // namespace eldoria::generation
