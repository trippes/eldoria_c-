#include "eldoria/generation/generation_config.hpp"
#include "eldoria/generation/generation_context.hpp"
#include "eldoria/generation/generation_graph.hpp"
#include "eldoria/generation/generation_seed.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
using namespace eldoria::generation;
namespace {
GenerationConfiguration valid_configuration(WorldSeed seed = 123456U) {
    return {GenerationSeed{seed},
        {eldoria::world::WorldId{1}, {{-32, -16}, {32, 16}}, {16, 8}},
        current_configuration_schema_version, "eldoria.test", {1, 0, 0}};
}
class TestStage final : public GenerationStage {
public:
    using Action = std::function<eldoria::core::Result<void>(GenerationContext&)>;
    TestStage(std::string id, std::initializer_list<std::string_view> dependencies, Action action = {})
        : id_{std::move(id)}, dependencies_{dependencies}, action_{std::move(action)} {}
    [[nodiscard]] std::string_view id() const noexcept override { return id_; }
    [[nodiscard]] std::span<const std::string_view> dependencies() const noexcept override { return dependencies_; }
    [[nodiscard]] eldoria::core::Result<void> execute(GenerationContext& context) const override {
        if (action_) return action_(context);
        return eldoria::core::Result<void>::success();
    }
private:
    std::string id_;
    std::vector<std::string_view> dependencies_;
    Action action_;
};
}
TEST_CASE("Named generation streams are stable and independent of request order") {
    const GenerationSeed seed{0x123456789ABCDEF0ULL};
    const auto terrain_first = seed.derive_stream("terrain");
    const auto climate_second = seed.derive_stream("climate");
    const auto climate_first = seed.derive_stream("climate");
    const auto terrain_second = seed.derive_stream("terrain");
    REQUIRE(terrain_first);
    REQUIRE(climate_first);
    REQUIRE(terrain_first.value() == terrain_second.value());
    REQUIRE(climate_first.value() == climate_second.value());
    REQUIRE(terrain_first.value() != climate_first.value());
    REQUIRE(terrain_first.value().stream_id <= (std::numeric_limits<std::uint64_t>::max() >> 1U));
    REQUIRE_FALSE(seed.derive_stream("").has_value());
    REQUIRE(GenerationSeed::derivation_version == "eldoria-fnv1a64-splitmix64-v1");
}
TEST_CASE("Generation configuration validates versions and the existing World Definition") {
    auto configuration = valid_configuration();
    REQUIRE(configuration.validate());
    auto unsupported_schema = configuration;
    unsupported_schema.configuration_schema_version = 99;
    REQUIRE_FALSE(unsupported_schema.validate());
    REQUIRE(unsupported_schema.validate().error().code == eldoria::core::ErrorCode::unsupported);
    auto invalid_world = configuration;
    invalid_world.world_definition.id = {};
    REQUIRE_FALSE(invalid_world.validate());
    auto invalid_generator = configuration;
    invalid_generator.generator_id.clear();
    REQUIRE_FALSE(invalid_generator.validate());
    auto invalid_version = configuration;
    invalid_version.generator_version.major = 0;
    REQUIRE_FALSE(invalid_version.validate());
}
TEST_CASE("Generation Configuration, World Definition and World Instance remain distinct") {
    const auto configuration = valid_configuration(987U);
    const auto instance = make_world_instance(configuration);
    REQUIRE(instance.definition.id == configuration.world_definition.id);
    REQUIRE(instance.definition.bounds.min == configuration.world_definition.bounds.min);
    REQUIRE(instance.generation.world_seed == 987U);
    REQUIRE(instance.generation.configuration_schema_version == current_configuration_schema_version);
    REQUIRE(instance.generation.generator_id == "eldoria.test");
    REQUIRE((instance.generation.generator_version == GenerationVersion{1, 0, 0}));
    REQUIRE(instance.generation.seed_derivation_version == GenerationSeed::derivation_version);
}
TEST_CASE("Generation graph uses a stable topological order for equivalent graphs") {
    const TestStage alpha{"alpha", {}};
    const TestStage beta{"beta", {"alpha"}};
    const TestStage gamma{"gamma", {"alpha"}};
    const TestStage delta{"delta", {"beta", "gamma"}};
    const std::vector<const GenerationStage*> first_order{&delta, &gamma, &beta, &alpha};
    const std::vector<const GenerationStage*> second_order{&beta, &alpha, &delta, &gamma};
    GenerationContext first_context{valid_configuration()};
    GenerationContext second_context{valid_configuration()};
    const GenerationGraph graph;
    const auto first = graph.execute(first_order, first_context);
    const auto second = graph.execute(second_order, second_context);
    REQUIRE(first);
    REQUIRE(second);
    REQUIRE((first.value().execution_order == std::vector<std::string>{"alpha", "beta", "gamma", "delta"}));
    REQUIRE(first.value().execution_order == second.value().execution_order);
}
TEST_CASE("Generation graph rejects duplicate IDs, repeated and missing dependencies, and cycles") {
    const TestStage duplicate_a{"same", {}};
    const TestStage duplicate_b{"same", {}};
    const TestStage duplicate_dependency{"dependent", {"base", "base"}};
    const TestStage missing{"missing", {"absent"}};
    const TestStage cycle_a{"cycle-a", {"cycle-b"}};
    const TestStage cycle_b{"cycle-b", {"cycle-a"}};
    const GenerationGraph graph;
    GenerationContext duplicate_context{valid_configuration()};
    const std::vector<const GenerationStage*> duplicates{&duplicate_a, &duplicate_b};
    const auto duplicate_result = graph.execute(duplicates, duplicate_context);
    REQUIRE_FALSE(duplicate_result);
    REQUIRE_FALSE(duplicate_context.diagnostics().empty());
    GenerationContext repeated_context{valid_configuration()};
    const TestStage base{"base", {}};
    const std::vector<const GenerationStage*> repeated{&base, &duplicate_dependency};
    REQUIRE_FALSE(graph.execute(repeated, repeated_context));
    REQUIRE_FALSE(repeated_context.diagnostics().empty());
    GenerationContext missing_context{valid_configuration()};
    const std::vector<const GenerationStage*> missing_graph{&missing};
    const auto missing_result = graph.execute(missing_graph, missing_context);
    REQUIRE_FALSE(missing_result);
    REQUIRE(missing_result.error().code == eldoria::core::ErrorCode::not_found);
    GenerationContext cycle_context{valid_configuration()};
    const std::vector<const GenerationStage*> cycle{&cycle_a, &cycle_b};
    const auto cycle_result = graph.execute(cycle, cycle_context);
    REQUIRE_FALSE(cycle_result);
    REQUIRE(cycle_result.error().code == eldoria::core::ErrorCode::invalid_state);
    REQUIRE_FALSE(cycle_context.diagnostics().empty());
}
TEST_CASE("Generation graph reports stage failure and stops later execution") {
    std::vector<std::string> executed;
    const TestStage first{"first", {}, [&](GenerationContext&) {
        executed.emplace_back("first");
        return eldoria::core::Result<void>::success();
    }};
    const TestStage failing{"failing", {"first"}, [&](GenerationContext&) {
        executed.emplace_back("failing");
        return eldoria::core::Result<void>::failure({eldoria::core::ErrorCode::invalid_state, "controlled failure"});
    }};
    const TestStage last{"last", {"failing"}, [&](GenerationContext&) {
        executed.emplace_back("last");
        return eldoria::core::Result<void>::success();
    }};
    const std::vector<const GenerationStage*> stages{&last, &failing, &first};
    GenerationContext context{valid_configuration()};
    const GenerationGraph graph;
    const auto result = graph.execute(stages, context);
    REQUIRE_FALSE(result);
    REQUIRE(result.error().code == eldoria::core::ErrorCode::invalid_state);
    REQUIRE(result.error().message.find("failing") != std::string::npos);
    REQUIRE((executed == std::vector<std::string>{"first", "failing"}));
    REQUIRE(context.diagnostics().size() == 1U);
    REQUIRE(context.diagnostics().front().context == "failing");
    REQUIRE(context.diagnostics().front().severity == eldoria::core::DiagnosticSeverity::error);
}
TEST_CASE("Generation context exposes typed outputs and stage-scoped RNG") {
    const auto configuration = valid_configuration(777U);
    GenerationContext first{configuration};
    GenerationContext second{configuration};
    const auto first_rng = first.create_rng("stage.sample");
    const auto second_rng = second.create_rng("stage.sample");
    REQUIRE(first_rng);
    REQUIRE(second_rng);
    auto rng_a = first_rng.value();
    auto rng_b = second_rng.value();
    REQUIRE(rng_a.next_u64() == rng_b.next_u64());
    REQUIRE(first.put_output<std::uint64_t>("sample", 42U));
    const auto output = first.output<std::uint64_t>("sample");
    REQUIRE(output);
    REQUIRE(output.value().get() == 42U);
    REQUIRE_FALSE(first.output<int>("sample"));
    REQUIRE_FALSE(first.output<int>("missing"));
    REQUIRE_FALSE(first.put_output<int>("sample", 9));
    REQUIRE_FALSE(first.put_output<int>("", 9));
    REQUIRE_FALSE(first.create_rng(""));
    REQUIRE(first.put_output<std::unique_ptr<int>>("move-only", std::make_unique<int>(7)));
    const auto move_only = first.output<std::unique_ptr<int>>("move-only");
    REQUIRE(move_only);
    REQUIRE(*move_only.value().get() == 7);
}
TEST_CASE("Different world seeds produce controlled, repeatable stage outputs") {
    const auto generate = [](WorldSeed seed) {
        GenerationContext context{valid_configuration(seed)};
        const TestStage stage{"sample", {}, [](GenerationContext& stage_context) {
            const auto created = stage_context.create_rng("sample");
            if (!created) return eldoria::core::Result<void>::failure(created.error());
            auto rng = created.value();
            return stage_context.put_output<std::uint64_t>("sample.value", rng.next_u64());
        }};
        const std::vector<const GenerationStage*> stages{&stage};
        const GenerationGraph graph;
        const auto report = graph.execute(stages, context);
        if (!report) return std::uint64_t{0};
        return context.output<std::uint64_t>("sample.value").value().get();
    };
    const auto first = generate(100U);
    REQUIRE(first == generate(100U));
    REQUIRE(first != generate(101U));
}
