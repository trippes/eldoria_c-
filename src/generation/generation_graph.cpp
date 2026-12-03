#include "eldoria/generation/generation_graph.hpp"
#include <map>
#include <set>
#include <string>
#include <utility>
namespace eldoria::generation {
core::Result<GenerationRunReport> GenerationGraph::execute(
    std::span<const GenerationStage* const> stages, GenerationContext& context) const {
    const auto configuration_valid = context.configuration().validate();
    if (!configuration_valid) return core::Result<GenerationRunReport>::failure(configuration_valid.error());
    std::map<std::string, const GenerationStage*, std::less<>> stage_by_id;
    std::map<std::string, std::set<std::string>, std::less<>> dependents;
    std::map<std::string, std::size_t, std::less<>> indegree;
    for (const auto* stage : stages) {
        if (stage == nullptr || stage->id().empty())
            return core::Result<GenerationRunReport>::failure({core::ErrorCode::invalid_argument, "Generation graph contains a null stage or an empty stage ID"});
        const std::string stage_id{stage->id()};
        if (!stage_by_id.emplace(stage_id, stage).second)
            return core::Result<GenerationRunReport>::failure({core::ErrorCode::invalid_argument, "Generation graph contains a duplicate stage ID: " + stage_id});
        indegree.emplace(stage_id, 0U);
    }
    for (const auto& [stage_id, stage] : stage_by_id) {
        std::set<std::string> unique_dependencies;
        for (const auto dependency_view : stage->dependencies()) {
            if (dependency_view.empty())
                return core::Result<GenerationRunReport>::failure({core::ErrorCode::invalid_argument, "Generation stage has an empty dependency ID: " + stage_id});
            const std::string dependency{dependency_view};
            if (!unique_dependencies.insert(dependency).second)
                return core::Result<GenerationRunReport>::failure({core::ErrorCode::invalid_argument, "Generation stage repeats a dependency: " + stage_id});
            if (!stage_by_id.contains(dependency))
                return core::Result<GenerationRunReport>::failure({core::ErrorCode::not_found, "Generation dependency '" + dependency + "' required by stage '" + stage_id + "' was not found"});
            dependents[dependency].insert(stage_id);
            ++indegree[stage_id];
        }
    }
    std::set<std::string, std::less<>> ready;
    for (const auto& [stage_id, count] : indegree) if (count == 0U) ready.insert(stage_id);
    std::vector<const GenerationStage*> ordered;
    ordered.reserve(stage_by_id.size());
    while (!ready.empty()) {
        const auto next = *ready.begin();
        ready.erase(ready.begin());
        ordered.push_back(stage_by_id.at(next));
        const auto children = dependents.find(next);
        if (children == dependents.end()) continue;
        for (const auto& child : children->second) {
            auto& count = indegree.at(child);
            --count;
            if (count == 0U) ready.insert(child);
        }
    }
    if (ordered.size() != stage_by_id.size())
        return core::Result<GenerationRunReport>::failure({core::ErrorCode::invalid_state, "Generation graph contains a dependency cycle"});
    GenerationRunReport report;
    report.execution_order.reserve(ordered.size());
    for (const auto* stage : ordered) {
        const auto result = stage->execute(context);
        if (!result) {
            const auto& error = result.error();
            context.add_diagnostic({core::DiagnosticSeverity::error, error.code, error.message, std::string{stage->id()}});
            return core::Result<GenerationRunReport>::failure({
                error.code, "Generation stage '" + std::string{stage->id()} + "' failed: " + error.message});
        }
        report.execution_order.emplace_back(stage->id());
    }
    report.diagnostics = context.diagnostics();
    return core::Result<GenerationRunReport>::success(std::move(report));
}
} // namespace eldoria::generation
