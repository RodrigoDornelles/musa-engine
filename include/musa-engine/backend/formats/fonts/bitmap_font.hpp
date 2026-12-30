#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

inline constexpr int kMaxGlyphSide = 256;
inline constexpr std::size_t kMaxFontPixels = 32u << 20;
inline constexpr std::uint32_t kMaxCodepoint = 0x10FFFFu;

struct GlyphBitmap {
    int width = 0;
    int height = 0;
    int left = 0;
    int top = 0;
    int advance = 0;
    std::vector<std::uint8_t> alpha;
};

struct BitmapFont {
    int ascent = 0;
    int descent = 0;
    std::unordered_map<std::uint32_t, GlyphBitmap> glyphs;
};

Result<BitmapFont> parse_bdf(std::span<const std::uint8_t> bytes);
Result<BitmapFont> parse_pcf(std::span<const std::uint8_t> bytes);
Result<std::vector<BitmapFont>> parse_otb(std::span<const std::uint8_t> bytes);

}
