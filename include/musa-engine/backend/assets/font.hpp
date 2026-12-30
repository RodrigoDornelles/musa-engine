#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "musa-engine/backend/formats/fonts/bitmap_font.hpp"

namespace musa::assets {

inline constexpr int kMinFontSize = 4;
inline constexpr int kMaxFontSize = 128;

struct FontMetrics {
    int ascent = 0;
    int descent = 0;
    int scale = 1;
    int source = 0;

    int line_height() const { return (ascent + descent) * scale; }
};

class FontFace {
public:
    static Result<std::shared_ptr<const FontFace>> parse(std::vector<std::uint8_t> bytes, std::string_view extension);
    ~FontFace();

    FontMetrics metrics(int size) const;
    bool has(const FontMetrics& metrics, std::uint32_t codepoint) const;
    int advance(const FontMetrics& metrics, std::uint32_t codepoint) const;
    GlyphBitmap rasterize(const FontMetrics& metrics, std::uint32_t codepoint) const;

private:
    struct Outline;

    FontFace();
    std::vector<BitmapFont> strikes_;
    std::unique_ptr<Outline> outline_;
};

std::span<const std::uint8_t> default_font_bytes();

}
