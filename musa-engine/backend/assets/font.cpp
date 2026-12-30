#include "musa-engine/backend/assets/font.hpp"

#include <algorithm>
#include <cmath>

#include "musa-engine/backend/formats/archive/gzip.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

#include "musa_fonts.hpp"

namespace musa::assets {

struct FontFace::Outline {
    std::vector<std::uint8_t> bytes;
    stbtt_fontinfo info{};

    float scale(int size) const { return stbtt_ScaleForMappingEmToPixels(&info, static_cast<float>(size)); }
};

FontFace::FontFace() = default;
FontFace::~FontFace() = default;

Result<std::shared_ptr<const FontFace>> FontFace::parse(std::vector<std::uint8_t> bytes, std::string_view extension) {
    if (bytes.size() >= 2 && bytes[0] == 0x1f && bytes[1] == 0x8b) {
        auto unpacked = gunzip(bytes, kMaxFontPixels);
        if (!unpacked) return std::unexpected{unpacked.error()};
        bytes = std::move(*unpacked);
    }
    const std::string_view head{reinterpret_cast<const char*>(bytes.data()), std::min<std::size_t>(bytes.size(), 9)};
    std::shared_ptr<FontFace> face{new FontFace()};
    if (head.starts_with("STARTFONT") || head.starts_with("\1fcp")) {
        auto font = head.starts_with("STARTFONT") ? parse_bdf(bytes) : parse_pcf(bytes);
        if (!font) return std::unexpected{font.error()};
        face->strikes_.push_back(std::move(*font));
        return face;
    }
    const bool sfnt = head.starts_with(std::string_view{"\0\1\0\0", 4}) || head.starts_with("true") || head.starts_with("OTTO") || head.starts_with("ttcf");
    if (!sfnt || bytes.size() < 64) return failure("unknown font format");

    if (extension != ".otb") {
        auto outline = std::make_unique<Outline>();
        outline->bytes = std::move(bytes);
        const int offset = stbtt_GetFontOffsetForIndex(outline->bytes.data(), 0);
        if (offset >= 0 && stbtt_InitFont(&outline->info, outline->bytes.data(), offset)) {
            face->outline_ = std::move(outline);
            return face;
        }
        bytes = std::move(outline->bytes);
    }
    auto strikes = parse_otb(bytes);
    if (!strikes) return std::unexpected{strikes.error()};
    face->strikes_ = std::move(*strikes);
    return face;
}

FontMetrics FontFace::metrics(int size) const {
    size = std::clamp(size, kMinFontSize, kMaxFontSize);
    if (outline_) {
        int ascent = 0, descent = 0, gap = 0;
        stbtt_GetFontVMetrics(&outline_->info, &ascent, &descent, &gap);
        const float scale = outline_->scale(size);
        return {static_cast<int>(std::ceil(static_cast<float>(ascent) * scale)), static_cast<int>(std::ceil(static_cast<float>(-descent) * scale)), 1, size};
    }
    const auto height = [&](std::size_t i) { return strikes_[i].ascent + strikes_[i].descent; };
    std::size_t best = 0;
    for (std::size_t i = 1; i < strikes_.size(); ++i) {
        const bool fits = height(i) <= size, best_fits = height(best) <= size;
        if (fits != best_fits ? fits : (fits ? height(i) > height(best) : height(i) < height(best))) best = i;
    }
    return {strikes_[best].ascent, strikes_[best].descent, std::max(1, size / height(best)), static_cast<int>(best)};
}

bool FontFace::has(const FontMetrics& metrics, std::uint32_t codepoint) const {
    if (outline_) return stbtt_FindGlyphIndex(&outline_->info, static_cast<int>(codepoint)) != 0;
    return strikes_[static_cast<std::size_t>(metrics.source)].glyphs.contains(codepoint);
}

int FontFace::advance(const FontMetrics& metrics, std::uint32_t codepoint) const {
    if (outline_) {
        int advance = 0, bearing = 0;
        stbtt_GetCodepointHMetrics(&outline_->info, static_cast<int>(codepoint), &advance, &bearing);
        return static_cast<int>(std::lround(static_cast<float>(advance) * outline_->scale(metrics.source)));
    }
    const auto& glyphs = strikes_[static_cast<std::size_t>(metrics.source)].glyphs;
    const auto found = glyphs.find(codepoint);
    return found == glyphs.end() ? 0 : found->second.advance * metrics.scale;
}

std::span<const std::uint8_t> default_font_bytes() { return {NotoSans_Regular_ASCII, NotoSans_Regular_ASCII_size}; }

GlyphBitmap FontFace::rasterize(const FontMetrics& metrics, std::uint32_t codepoint) const {
    if (!outline_) {
        const auto& glyphs = strikes_[static_cast<std::size_t>(metrics.source)].glyphs;
        const auto found = glyphs.find(codepoint);
        return found == glyphs.end() ? GlyphBitmap{} : found->second;
    }
    const float scale = outline_->scale(metrics.source);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetCodepointBitmapBox(&outline_->info, static_cast<int>(codepoint), scale, scale, &x0, &y0, &x1, &y1);
    GlyphBitmap glyph;
    glyph.width = std::clamp(x1 - x0, 0, kMaxGlyphSide);
    glyph.height = std::clamp(y1 - y0, 0, kMaxGlyphSide);
    glyph.left = x0;
    glyph.top = -y0;
    glyph.alpha.assign(static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height), 0);
    if (!glyph.alpha.empty()) stbtt_MakeCodepointBitmap(&outline_->info, glyph.alpha.data(), glyph.width, glyph.height, glyph.width, scale, scale, static_cast<int>(codepoint));
    return glyph;
}

}
