#pragma once

#include <cstdint>

namespace eldoria::core::time
{

/// Monotonic simulation-time unit owned by a single World Instance.
using WorldTick = std::uint64_t;

inline constexpr WorldTick ticks_per_real_second = 60;

} // namespace eldoria::core::time
