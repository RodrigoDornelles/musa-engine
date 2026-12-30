#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace musa::text {

inline constexpr std::uint32_t kReplacement = 0xFFFDu;

inline std::uint32_t next_codepoint(std::string_view& text) {
    const auto lead = static_cast<std::uint8_t>(text.front());
    std::size_t length = 1;
    std::uint32_t value = lead;
    std::uint32_t lowest = 0;
    if (lead >= 0xF0 && lead <= 0xF4) {
        length = 4;
        value = lead & 0x07u;
        lowest = 0x10000u;
    } else if ((lead & 0xF0) == 0xE0) {
        length = 3;
        value = lead & 0x0Fu;
        lowest = 0x800u;
    } else if ((lead & 0xE0) == 0xC0) {
        length = 2;
        value = lead & 0x1Fu;
        lowest = 0x80u;
    } else if (lead >= 0x80) {
        text.remove_prefix(1);
        return kReplacement;
    }
    if (length > text.size()) {
        text.remove_prefix(1);
        return kReplacement;
    }
    for (std::size_t i = 1; i < length; ++i) {
        const auto byte = static_cast<std::uint8_t>(text[i]);
        if ((byte & 0xC0) != 0x80) {
            text.remove_prefix(i);
            return kReplacement;
        }
        value = (value << 6) | (byte & 0x3Fu);
    }
    text.remove_prefix(length);
    return value < lowest || value > 0x10FFFFu ? kReplacement : value;
}

}
