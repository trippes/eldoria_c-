#pragma once

#include <cstdint>
#include <string_view>

namespace eldoria::simulation
{

/// Canonical, field-by-field state digest writer.
/// Integers are encoded least-significant byte first; object memory is never read.
class DeterministicStateHasher final
{
public:
    static constexpr const char* algorithm_version = "fnv1a64-le-v1";

    constexpr DeterministicStateHasher() noexcept = default;

    void append_u8(std::string_view field_name, std::uint8_t value) noexcept
    {
        begin_field(field_name, 0x01U);
        append_byte(value);
    }

    void append_u32(std::string_view field_name, std::uint32_t value) noexcept
    {
        begin_field(field_name, 0x02U);
        append_u64_raw(value, 4U);
    }

    void append_u64(std::string_view field_name, std::uint64_t value) noexcept
    {
        begin_field(field_name, 0x03U);
        append_u64_raw(value, 8U);
    }

    void append_i32(std::string_view field_name, std::int32_t value) noexcept
    {
        begin_field(field_name, 0x04U);
        append_u64_raw(static_cast<std::uint32_t>(value), 4U);
    }

    void append_string(
        std::string_view field_name,
        std::string_view value) noexcept
    {
        begin_field(field_name, 0x05U);
        append_u64_raw(static_cast<std::uint64_t>(value.size()), 8U);
        for (const unsigned char byte : value)
        {
            append_byte(byte);
        }
    }

    [[nodiscard]] constexpr std::uint64_t finish() const noexcept
    {
        return hash_;
    }

private:
    static constexpr std::uint64_t offset_basis = 14695981039346656037ULL;
    static constexpr std::uint64_t prime = 1099511628211ULL;

    void append_byte(std::uint8_t byte) noexcept
    {
        hash_ ^= byte;
        hash_ *= prime;
    }

    void append_u64_raw(std::uint64_t value, unsigned int byte_count) noexcept
    {
        for (unsigned int index = 0; index < byte_count; ++index)
        {
            append_byte(static_cast<std::uint8_t>(value & 0xffU));
            value >>= 8U;
        }
    }

    void begin_field(std::string_view name, std::uint8_t type_tag) noexcept
    {
        append_u64_raw(static_cast<std::uint64_t>(name.size()), 8U);
        for (const unsigned char byte : name)
        {
            append_byte(byte);
        }
        append_byte(type_tag);
    }

    std::uint64_t hash_{offset_basis};
};

} // namespace eldoria::simulation
