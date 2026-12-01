#pragma once

#include "eldoria/core/time/world_tick.hpp"

#include <algorithm>
#include <compare>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace eldoria::simulation
{

/// Stable ordering contract for a future scheduled event.
/// This is a value key only; it does not own or schedule events.
struct EventOrderKey final
{
    core::time::WorldTick scheduled_tick{0};
    std::int32_t priority{0};
    std::uint64_t stable_sequence{0};

    [[nodiscard]] friend constexpr auto operator<=>(
        const EventOrderKey&,
        const EventOrderKey&) noexcept = default;
};

/// Issues monotonically increasing sequence values without wrapping.
/// The maximum uint64 value may be issued once; later requests fail.
class StableSequenceGenerator final
{
public:
    explicit constexpr StableSequenceGenerator(
        std::uint64_t first_value = 0) noexcept
        : next_value_{first_value}
    {
    }

    constexpr StableSequenceGenerator(std::uint64_t next_value, bool exhausted) noexcept
        : next_value_{next_value}, exhausted_{exhausted}
    {
    }

    [[nodiscard]] constexpr std::optional<std::uint64_t> next() noexcept
    {
        if (exhausted_)
        {
            return std::nullopt;
        }

        const auto issued = next_value_;
        if (next_value_ == std::numeric_limits<std::uint64_t>::max())
        {
            exhausted_ = true;
        }
        else
        {
            ++next_value_;
        }
        return issued;
    }

    [[nodiscard]] constexpr std::uint64_t next_value() const noexcept
    {
        return next_value_;
    }

    [[nodiscard]] constexpr bool exhausted() const noexcept
    {
        return exhausted_;
    }

private:
    std::uint64_t next_value_{0};
    bool exhausted_{false};
};

/// Rejects ambiguous duplicate keys before an event collection is ordered.
inline void validate_unique_event_order_keys(
    std::span<const EventOrderKey> keys)
{
    std::vector<EventOrderKey> sorted{keys.begin(), keys.end()};
    std::sort(sorted.begin(), sorted.end());

    if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end())
    {
        throw std::invalid_argument{
            "Duplicate event ordering key; stable_sequence must be unique"};
    }
}

/// Orders keys in place and rejects duplicate complete ordering keys.
inline void sort_event_order_keys(std::span<EventOrderKey> keys)
{
    validate_unique_event_order_keys(keys);
    std::sort(keys.begin(), keys.end());
}

} // namespace eldoria::simulation
