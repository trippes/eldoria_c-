#pragma once

#include <cstdint>
#include <limits>

namespace eldoria::core::time
{

/// Monotonic simulation-time unit owned by a single World Instance.
using WorldTick = std::uint64_t;

inline constexpr WorldTick ticks_per_real_second = 60;

/// Adds two ticks without unsigned wraparound. On failure, result is unchanged.
[[nodiscard]] constexpr bool try_add(
    WorldTick lhs,
    WorldTick rhs,
    WorldTick& result) noexcept
{
    if (rhs > std::numeric_limits<WorldTick>::max() - lhs)
    {
        return false;
    }

    result = lhs + rhs;
    return true;
}

/// Subtracts two ticks without unsigned underflow. On failure, result is unchanged.
[[nodiscard]] constexpr bool try_subtract(
    WorldTick lhs,
    WorldTick rhs,
    WorldTick& result) noexcept
{
    if (rhs > lhs)
    {
        return false;
    }

    result = lhs - rhs;
    return true;
}

/// Multiplies two ticks without unsigned wraparound. On failure, result is unchanged.
[[nodiscard]] constexpr bool try_multiply(
    WorldTick lhs,
    WorldTick rhs,
    WorldTick& result) noexcept
{
    if (lhs != 0 && rhs > std::numeric_limits<WorldTick>::max() / lhs)
    {
        return false;
    }

    result = lhs * rhs;
    return true;
}

} // namespace eldoria::core::time
