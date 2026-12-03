#pragma once

#include <compare>
#include <cstdint>

namespace eldoria::core
{

/// A type-safe 64-bit identifier. Distinct Tag types produce distinct ID types.
/// Zero is reserved as the invalid/unassigned value.
template <typename Tag>
struct StrongId final
{
    std::uint64_t value{0};

    [[nodiscard]] explicit constexpr operator bool() const noexcept
    {
        return value != 0;
    }

    [[nodiscard]] friend constexpr auto operator<=>(
        const StrongId&, const StrongId&) noexcept = default;
};

} // namespace eldoria::core
