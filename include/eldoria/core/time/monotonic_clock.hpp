#pragma once

#include <cstdint>

namespace eldoria::core::time
{

/// Provides a monotonically increasing timestamp in nanoseconds.
///
/// The timestamp has an arbitrary origin. It is suitable only for measuring
/// elapsed time; it must never be interpreted as calendar or wall-clock time.
class MonotonicClock
{
public:
    virtual ~MonotonicClock() = default;

    [[nodiscard]] virtual std::uint64_t now_nanoseconds() noexcept = 0;
};

} // namespace eldoria::core::time
