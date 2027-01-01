#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <tuple>
#include <vector>

#include "musa-engine/backend/assets/font.hpp"
#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/backend/assets/text_effect.hpp"

namespace musa::assets {

using FontId = std::uint32_t;

inline constexpr int kAtlasSize = 1024;
inline constexpr std::size_t kAtlasMaxPages = 8;
inline constexpr std::size_t kMaxTextLayers = 16;
inline constexpr std::size_t kMaxStyledFonts = 256;
inline constexpr std::size_t kTextCacheEntries = 8;

struct AtlasSlot {
    TextureId texture = 0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

class GlyphAtlas {
public:
    AtlasSlot add(Library& library, const GlyphBitmap& glyph);
    std::size_t pages() const { return pages_.size(); }

private:
    struct Page {
        TextureId texture = 0;
        int x = 0;
        int y = 0;
        int row = 0;
    };

    std::vector<Page> pages_;
};

struct TextSize {
    int width = 0;
    int height = 0;
};

class Fonts {
public:
    FontId find(const std::string& path, int size) const;
    Result<FontId> add(const std::string& path, int size, std::vector<std::uint8_t> bytes, std::string_view extension);
    bool valid(FontId id) const { return id >= 1 && id <= fonts_.size(); }
    int line_height(FontId id) const;
    TextSize measure(FontId id, std::string_view text) const;
    void layout(Library& library, FontId id, std::string_view text, int x, int y, std::vector<GlyphQuad>& out);
    Result<FontId> shadow(FontId id, const TextLayer& layer);
    std::span<const TextLayer> layers(FontId id) const;
    void paint(Library& library, TextureId target, FontId id, std::string_view text, int x, int y, const TextColor& color);
    std::size_t cached_texts() const { return cache_.size(); }
    std::size_t cached_bytes() const;
    const GlyphAtlas& atlas() const { return atlas_; }

private:
    struct Glyph {
        AtlasSlot slot;
        int left = 0;
        int top = 0;
    };

    struct Font {
        std::shared_ptr<const FontFace> face;
        FontMetrics metrics;
        std::vector<TextLayer> layers;
    };

    struct Cached {
        FontId font = 0;
        TextColor color{};
        std::string text;
        ComposedText composed;
    };

    const Glyph& glyph(Library& library, const Font& font, std::uint32_t codepoint);

    std::unordered_map<std::string, std::shared_ptr<const FontFace>> faces_;
    std::map<std::pair<std::string, int>, FontId> ids_;
    std::map<std::tuple<const FontFace*, int, std::uint32_t>, Glyph> glyphs_;
    std::vector<Font> fonts_;
    std::map<std::tuple<FontId, int, int, TextColor>, FontId> styles_;
    std::vector<Cached> cache_;
    GlyphAtlas atlas_;
};

}
