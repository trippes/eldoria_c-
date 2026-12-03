#pragma once
#include "eldoria/core/error.hpp"
#include "eldoria/generation/generation_stage.hpp"
#include <span>
#include <string>
#include <vector>
namespace eldoria::generation {
struct GenerationRunReport final {
    std::vector<std::string> execution_order;
    std::vector<core::Diagnostic> diagnostics;
};
/// Stable lexicographic topological order; single-threaded and fail-fast.
class GenerationGraph final {
public:
    [[nodiscard]] core::Result<GenerationRunReport> execute(
        std::span<const GenerationStage* const> stages, GenerationContext& context) const;
};
} // namespace eldoria::generation
