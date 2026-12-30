#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace musa::assets {

struct Reader {
    std::span<const std::uint8_t> bytes;
    bool ok = true;

    std::uint32_t read(std::size_t at, unsigned size, bool big) {
        if (at > bytes.size() || size > bytes.size() - at) {
            ok = false;
            return 0;
        }
        std::uint32_t value = 0;
        for (unsigned i = 0; i < size; ++i) value |= static_cast<std::uint32_t>(bytes[at + i]) << (8u * (big ? size - 1 - i : i));
        return value;
    }

    std::uint8_t u8(std::size_t at) { return static_cast<std::uint8_t>(read(at, 1, true)); }
    std::int8_t i8(std::size_t at) { return static_cast<std::int8_t>(u8(at)); }
    std::uint16_t u16(std::size_t at, bool big = true) { return static_cast<std::uint16_t>(read(at, 2, big)); }
    std::int16_t i16(std::size_t at, bool big = true) { return static_cast<std::int16_t>(u16(at, big)); }
    std::uint32_t u32(std::size_t at, bool big = true) { return read(at, 4, big); }
};

}
