#pragma once

#include <cmath>
#include <type_traits>

namespace eldoria::core::math
{

/// Two-dimensional vector for arithmetic scalar types.
/// Coordinates are value types; world/grid semantics belong to higher layers.
template <typename T>
    requires std::is_arithmetic_v<T>
struct Vector2 final
{
    T x{};
    T y{};

    [[nodiscard]] friend constexpr bool operator==(
        const Vector2&, const Vector2&) noexcept = default;

    [[nodiscard]] friend constexpr Vector2 operator+(
        const Vector2& lhs, const Vector2& rhs) noexcept
    {
        return {static_cast<T>(lhs.x + rhs.x), static_cast<T>(lhs.y + rhs.y)};
    }

    [[nodiscard]] friend constexpr Vector2 operator-(
        const Vector2& lhs, const Vector2& rhs) noexcept
    {
        return {static_cast<T>(lhs.x - rhs.x), static_cast<T>(lhs.y - rhs.y)};
    }

    [[nodiscard]] friend constexpr Vector2 operator*(
        const Vector2& value, T scalar) noexcept
    {
        return {static_cast<T>(value.x * scalar), static_cast<T>(value.y * scalar)};
    }

    [[nodiscard]] constexpr T dot(const Vector2& other) const noexcept
    {
        return static_cast<T>(x * other.x + y * other.y);
    }

    [[nodiscard]] double length() const noexcept
    {
        return std::hypot(static_cast<double>(x), static_cast<double>(y));
    }

    [[nodiscard]] double distance_to(const Vector2& other) const noexcept
    {
        return std::hypot(
            static_cast<double>(x) - static_cast<double>(other.x),
            static_cast<double>(y) - static_cast<double>(other.y));
    }
};

using Vector2f = Vector2<float>;
using Vector2d = Vector2<double>;
using Vector2i = Vector2<int>;

} // namespace eldoria::core::math
