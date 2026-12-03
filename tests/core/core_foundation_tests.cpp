#include "eldoria/core/error.hpp"
#include "eldoria/core/math/vector2.hpp"
#include "eldoria/core/numeric/checked_arithmetic.hpp"
#include "eldoria/core/random/deterministic_rng.hpp"
#include "eldoria/core/strong_id.hpp"
#include "eldoria/simulation/action_system.hpp"
#include "eldoria/simulation/deterministic_rng.hpp"
#include "eldoria/simulation/simulation_scheduler.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <cstdint>
#include <type_traits>

namespace
{
struct ActorTag final {};
struct ActionTag final {};
using Actor = eldoria::core::StrongId<ActorTag>;
using Action = eldoria::core::StrongId<ActionTag>;
}

TEST_CASE("Core strong IDs cannot be mixed across tag types")
{
    STATIC_REQUIRE(!std::is_same_v<Actor, Action>);
    STATIC_REQUIRE(!std::is_convertible_v<Actor, Action>);
    REQUIRE_FALSE(static_cast<bool>(Actor{}));
    REQUIRE(static_cast<bool>(Actor{42}));
    REQUIRE(Actor{42}.value == 42);
    REQUIRE(Actor{42} < Actor{43});

    STATIC_REQUIRE(std::is_same_v<
        eldoria::simulation::ActorId,
        eldoria::core::StrongId<eldoria::simulation::ActorIdTag>>);
    STATIC_REQUIRE(std::is_same_v<
        eldoria::simulation::ActionId,
        eldoria::core::StrongId<eldoria::simulation::ActionIdTag>>);
    STATIC_REQUIRE(std::is_same_v<
        eldoria::simulation::EventId,
        eldoria::core::StrongId<eldoria::simulation::EventIdTag>>);
}

TEST_CASE("Core Vector2 provides arithmetic, dot product and Euclidean metrics")
{
    using eldoria::core::math::Vector2d;
    const Vector2d a{3.0, 4.0};
    const Vector2d b{1.0, 2.0};

    REQUIRE(a + b == Vector2d{4.0, 6.0});
    REQUIRE(a - b == Vector2d{2.0, 2.0});
    REQUIRE(a * 2.0 == Vector2d{6.0, 8.0});
    REQUIRE(a.dot(b) == 11.0);
    REQUIRE(a.length() == 5.0);
    REQUIRE(std::abs(a.distance_to(b) - std::sqrt(8.0)) < 1e-12);
}

TEST_CASE("Core Result carries either a value or a structured error")
{
    using eldoria::core::Error;
    using eldoria::core::ErrorCode;
    using eldoria::core::Result;

    const auto success = Result<int>::success(17);
    REQUIRE(success.has_value());
    REQUIRE(success.value() == 17);

    const auto failure = Result<int>::failure(
        Error{ErrorCode::out_of_range, "outside supported range"});
    REQUIRE_FALSE(failure.has_value());
    REQUIRE(failure.error().code == ErrorCode::out_of_range);
    REQUIRE(failure.error().message == "outside supported range");

    const auto void_success = Result<void>::success();
    REQUIRE(void_success.has_value());
    const auto void_failure = Result<void>::failure(
        Error{ErrorCode::invalid_state, "invalid"});
    REQUIRE_FALSE(void_failure.has_value());
    REQUIRE(void_failure.error().code == ErrorCode::invalid_state);
}

TEST_CASE("Core PCG32 preserves deterministic output and continuation state")
{
    using eldoria::core::random::DeterministicRng;
    REQUIRE(std::string_view{DeterministicRng::algorithm_version} == "pcg32-xsh-rr-v1");

    DeterministicRng first{123456U, 7U};
    DeterministicRng second{123456U, 7U};
    REQUIRE(first.next_u32() == second.next_u32());

    const auto checkpoint = first.state();
    const auto expected_next = first.next_u32();
    auto restored = DeterministicRng::from_state(checkpoint);
    REQUIRE(restored.next_u32() == expected_next);

    REQUIRE(first.bounded(1U) == 0U);
    REQUIRE_THROWS_AS(first.bounded(0U), std::invalid_argument);
    REQUIRE_THROWS_AS(DeterministicRng::from_state({1U, 2U}), std::invalid_argument);
}

TEST_CASE("Simulation RNG compatibility name resolves to the Core implementation")
{
    eldoria::simulation::DeterministicRng simulation_rng{99U, 3U};
    eldoria::core::random::DeterministicRng core_rng{99U, 3U};
    REQUIRE(simulation_rng.next_u64() == core_rng.next_u64());
}

TEST_CASE("Core checked arithmetic rejects overflow without changing output")
{
    using eldoria::core::numeric::try_add;
    using eldoria::core::numeric::try_cast;
    using eldoria::core::numeric::try_multiply;
    using eldoria::core::numeric::try_subtract;

    int signed_result = 77;
    REQUIRE(try_add(20, 22, signed_result));
    REQUIRE(signed_result == 42);
    REQUIRE_FALSE(try_add(std::numeric_limits<int>::max(), 1, signed_result));
    REQUIRE(signed_result == 42);
    REQUIRE_FALSE(try_subtract(std::numeric_limits<int>::min(), 1, signed_result));
    REQUIRE(signed_result == 42);
    REQUIRE_FALSE(try_multiply(std::numeric_limits<int>::min(), -1, signed_result));
    REQUIRE(signed_result == 42);

    unsigned int unsigned_result = 9;
    REQUIRE_FALSE(try_subtract(0U, 1U, unsigned_result));
    REQUIRE(unsigned_result == 9U);
    REQUIRE_FALSE(try_multiply(std::numeric_limits<unsigned int>::max(), 2U, unsigned_result));
    REQUIRE(unsigned_result == 9U);

    std::uint8_t narrow = 5;
    REQUIRE_FALSE(try_cast<std::uint8_t>(300U, narrow));
    REQUIRE(narrow == 5);
    REQUIRE(try_cast<std::uint8_t>(42U, narrow));
    REQUIRE(narrow == 42);
}
