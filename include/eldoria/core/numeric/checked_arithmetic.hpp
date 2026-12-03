#pragma once

#include <limits>
#include <type_traits>
#include <utility>

namespace eldoria::core::numeric
{
template <typename T>
    requires (std::is_integral_v<T> && !std::is_same_v<T, bool>)
[[nodiscard]] constexpr bool try_add(T lhs, T rhs, T& output) noexcept
{
    if constexpr (std::is_unsigned_v<T>) {
        if (rhs > std::numeric_limits<T>::max() - lhs) return false;
    } else {
        if ((rhs > 0 && lhs > std::numeric_limits<T>::max() - rhs)
            || (rhs < 0 && lhs < std::numeric_limits<T>::min() - rhs)) return false;
    }
    output = static_cast<T>(lhs + rhs);
    return true;
}

template <typename T>
    requires std::is_integral_v<T>
[[nodiscard]] constexpr bool try_subtract(T lhs, T rhs, T& output) noexcept
{
    if constexpr (std::is_unsigned_v<T>) {
        if (lhs < rhs) return false;
    } else {
        if ((rhs < 0 && lhs > std::numeric_limits<T>::max() + rhs)
            || (rhs > 0 && lhs < std::numeric_limits<T>::min() + rhs)) return false;
    }
    output = static_cast<T>(lhs - rhs);
    return true;
}

template <typename T>
    requires std::is_integral_v<T>
[[nodiscard]] constexpr bool try_multiply(T lhs, T rhs, T& output) noexcept
{
    if (lhs == 0 || rhs == 0) { output = 0; return true; }
    if constexpr (std::is_unsigned_v<T>) {
        if (rhs > std::numeric_limits<T>::max() / lhs) return false;
    } else {
        constexpr auto minimum = std::numeric_limits<T>::min();
        constexpr auto maximum = std::numeric_limits<T>::max();
        if ((lhs == -1 && rhs == minimum) || (rhs == -1 && lhs == minimum)) return false;
        if (lhs > 0) {
            if ((rhs > 0 && lhs > maximum / rhs)
                || (rhs < 0 && rhs < minimum / lhs)) return false;
        } else {
            if ((rhs > 0 && lhs < minimum / rhs)
                || (rhs < 0 && lhs < maximum / rhs)) return false;
        }
    }
    output = static_cast<T>(lhs * rhs);
    return true;
}

template <typename To, typename From>
    requires (std::is_integral_v<To> && std::is_integral_v<From>
        && !std::is_same_v<To, bool> && !std::is_same_v<From, bool>)
[[nodiscard]] constexpr bool try_cast(From value, To& output) noexcept
{
    if (!std::in_range<To>(value)) return false;
    output = static_cast<To>(value);
    return true;
}
} // namespace eldoria::core::numeric
