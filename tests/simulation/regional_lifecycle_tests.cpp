#include "eldoria/simulation/regional_lifecycle.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

using namespace eldoria::simulation;

namespace
{
RegionalLifecycleRecord remote_region()
{
    RegionalLifecycleRecord record;
    record.world = eldoria::world::WorldId{7};
    record.local_area = eldoria::world::LocalAreaId{12};
    record.state = RegionalLifecycleState::remote;
    record.lod = SimulationLod::low;
    record.last_committed_world_tick = 60;
    record.last_committed_world_day = 1;
    return record;
}
} // namespace

TEST_CASE("Regional lifecycle rejects invalid state and continuation combinations")
{
    auto record = remote_region();
    REQUIRE(validate_regional_lifecycle(record));
    record.lod = SimulationLod::high;
    CHECK_FALSE(validate_regional_lifecycle(record));

    record = remote_region();
    record.state = RegionalLifecycleState::catching_up;
    record.catch_up_target_tick = 120;
    record.next_catch_up_tick = 0;
    CHECK_FALSE(validate_regional_lifecycle(record));

    record = remote_region();
    record.policy_version = 0;
    CHECK_FALSE(validate_regional_lifecycle(record));

    record = remote_region();
    record.lod = static_cast<SimulationLod>(255);
    CHECK_FALSE(validate_regional_lifecycle(record));

    record = remote_region();
    record.state = RegionalLifecycleState::catching_up;
    record.catch_up_target_tick = 120;
    record.next_catch_up_tick = 63;
    CHECK_FALSE(validate_regional_lifecycle(record));
}

TEST_CASE("Remote transition requires an idle active region and monotonic commit time")
{
    RegionalLifecycleRecord record;
    record.world = eldoria::world::WorldId{7};
    record.local_area = eldoria::world::LocalAreaId{12};
    record.last_committed_world_tick = 100;
    const auto original = record;

    CHECK_FALSE(transition_region_to_remote(record, 100, 2, true));
    CHECK(record == original);
    CHECK_FALSE(transition_region_to_remote(record, 99, 2, false));
    CHECK(record == original);

    record.last_committed_world_day = 2;
    const auto day_checkpoint = record;
    CHECK_FALSE(transition_region_to_remote(record, 120, 1, false));
    CHECK(record == day_checkpoint);

    REQUIRE(transition_region_to_remote(record, 120, 2, false));
    CHECK(record.state == RegionalLifecycleState::remote);
    CHECK(record.lod == SimulationLod::low);
    CHECK(record.last_committed_world_tick == 120);
    CHECK(record.last_committed_world_day == 2);
    REQUIRE(validate_regional_lifecycle(record));
}

TEST_CASE("Catch-up continuation advances monotonically and activates only at its target")
{
    auto record = remote_region();
    REQUIRE(begin_regional_catch_up(record, 150));
    CHECK(record.state == RegionalLifecycleState::catching_up);
    CHECK(record.next_catch_up_tick == 61);
    CHECK(record.catch_up_target_tick == 150);

    const auto before_invalid_batch = record;
    CHECK_FALSE(commit_regional_catch_up_batch(record, 62, 80));
    CHECK(record == before_invalid_batch);
    CHECK_FALSE(commit_regional_catch_up_batch(record, 61, 151));
    CHECK(record == before_invalid_batch);

    REQUIRE(commit_regional_catch_up_batch(record, 61, 100));
    CHECK(record.state == RegionalLifecycleState::catching_up);
    CHECK(record.last_committed_world_tick == 100);
    CHECK(record.next_catch_up_tick == 101);

    REQUIRE(commit_regional_catch_up_batch(record, 101, 150));
    CHECK(record.state == RegionalLifecycleState::active);
    CHECK(record.lod == SimulationLod::high);
    CHECK(record.last_committed_world_tick == 150);
    CHECK(record.catch_up_target_tick == 0);
    CHECK(record.next_catch_up_tick == 0);
    REQUIRE(validate_regional_lifecycle(record));
}

TEST_CASE("Catch-up at the current world tick activates without manufacturing work")
{
    auto record = remote_region();
    REQUIRE(begin_regional_catch_up(record, 60));
    CHECK(record.state == RegionalLifecycleState::active);
    CHECK(record.lod == SimulationLod::high);
    CHECK(record.last_committed_world_tick == 60);
}

TEST_CASE("Activation ordering is deterministic and follows contract priority")
{
    const std::array requests{RegionalActivationRequest{{7}, {3}, false, false, false, false, 5},
                              RegionalActivationRequest{{7}, {2}, true, false, false, false, 90},
                              RegionalActivationRequest{{7}, {1}, false, true, false, false, 80},
                              RegionalActivationRequest{{6}, {9}, false, false, true, false, 10},
                              RegionalActivationRequest{{7}, {4}, false, false, false, false, 10}};

    std::vector<RegionalActivationPriority> priorities;
    for (const auto &request : requests)
        priorities.push_back(activation_priority(request));
    std::sort(priorities.begin(), priorities.end());

    REQUIRE(priorities.size() == 5);
    CHECK(priorities[0].priority_class == 0);
    CHECK(priorities[1].priority_class == 1);
    CHECK(priorities[2].priority_class == 2);
    CHECK(priorities[3].last_committed_world_tick == 5);
    CHECK(priorities[4].last_committed_world_tick == 10);
}

TEST_CASE("System capability declarations fail closed without parity or invariant evidence")
{
    RegionalSystemCapability capability{
        "ecology.daily", RegionalExecutionCapability::exact_sequential, 1, 1, 0, false, false};
    REQUIRE(validate_regional_capability(capability));

    capability.capability = RegionalExecutionCapability::exact_batched;
    CHECK_FALSE(validate_regional_capability(capability));
    capability.canonical_parity_verified = true;
    REQUIRE(validate_regional_capability(capability));

    capability.capability = RegionalExecutionCapability::bounded_approximation;
    capability.maximum_error_ppm = 1000;
    CHECK_FALSE(validate_regional_capability(capability));
    capability.invariant_contract_verified = true;
    REQUIRE(validate_regional_capability(capability));

    capability.system_id = "invalid id";
    CHECK_FALSE(validate_regional_capability(capability));
}
