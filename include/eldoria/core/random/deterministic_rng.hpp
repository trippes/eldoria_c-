#pragma once

#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace eldoria::core::random
{

/// Explicit continuation state for the versioned PCG32 generator.
struct DeterministicRngState final
{
    std::uint64_t state{0};
    std::uint64_t increment{1};

    [[nodiscard]] friend constexpr bool operator==(
        const DeterministicRngState&,
        const DeterministicRngState&) noexcept = default;
};

/// PCG-XSH-RR 64/32 (PCG32), algorithm version 1.
class DeterministicRng final
{
public:
    static constexpr const char* algorithm_version = "pcg32-xsh-rr-v1";

    explicit DeterministicRng(std::uint64_t seed, std::uint64_t stream_id = 0)
    {
        if (stream_id > (std::numeric_limits<std::uint64_t>::max() >> 1U))
            throw std::invalid_argument{"RNG stream id exceeds the supported range"};

        increment_ = (stream_id << 1U) | 1U;
        state_ = 0;
        static_cast<void>(next_u32());
        state_ += seed;
        static_cast<void>(next_u32());
    }

    [[nodiscard]] static DeterministicRng from_state(DeterministicRngState state)
    {
        if ((state.increment & 1U) == 0U)
            throw std::invalid_argument{"PCG32 continuation state requires an odd increment"};
        return DeterministicRng{state, StateTag{}};
    }

    [[nodiscard]] std::uint32_t next_u32() noexcept
    {
        const auto old_state = state_;
        state_ = old_state * 6364136223846793005ULL + increment_;
        const auto shifted = static_cast<std::uint32_t>(
            ((old_state >> 18U) ^ old_state) >> 27U);
        const auto rotation = static_cast<int>(old_state >> 59U);
        return std::rotr(shifted, rotation);
    }

    [[nodiscard]] std::uint64_t next_u64() noexcept
    {
        const auto high = static_cast<std::uint64_t>(next_u32());
        const auto low = static_cast<std::uint64_t>(next_u32());
        return (high << 32U) | low;
    }

    /// Uniform integer in [0, bound), using rejection sampling.
    [[nodiscard]] std::uint32_t bounded(std::uint32_t bound)
    {
        if (bound == 0U)
            throw std::invalid_argument{"RNG upper bound must be greater than zero"};

        const auto threshold = static_cast<std::uint32_t>(0U - bound) % bound;
        for (;;)
        {
            const auto value = next_u32();
            if (value >= threshold)
                return value % bound;
        }
    }

    [[nodiscard]] DeterministicRngState state() const noexcept
    {
        return {state_, increment_};
    }

private:
    struct StateTag final {};

    constexpr DeterministicRng(DeterministicRngState state, StateTag) noexcept
        : state_{state.state}, increment_{state.increment} {}

    std::uint64_t state_{0};
    std::uint64_t increment_{1};
};

} // namespace eldoria::core::random
