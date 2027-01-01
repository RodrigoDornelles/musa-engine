#include "musa-engine/backend/assets/text.hpp"

#include <algorithm>
#include <cstring>

#include "musa-engine/common/text/utf8.hpp"

namespace musa::assets {

namespace {

template <class Step, class Line>
void walk(const FontFace& face, const FontMetrics& metrics, std::string_view text, Step step, Line line) {
    while (!text.empty()) {
        std::uint32_t codepoint = text::next_codepoint(text);
        if (codepoint == '\n') {
            line();
            continue;
        }
        if (codepoint == '\r') continue;
        if (!face.has(metrics, codepoint)) codepoint = '?';
        step(codepoint, face.advance(metrics, codepoint));
    }
}

}

AtlasSlot GlyphAtlas::add(Library& library, const GlyphBitmap& glyph) {
    const int width = glyph.width + 1, height = glyph.height + 1;
    if (glyph.width <= 0 || glyph.height <= 0 || width > kAtlasSize || height > kAtlasSize) return {};
    const auto fits = [&](Page& page) {
        if (page.x + width > kAtlasSize) {
            page.x = 0;
            page.y += page.row;
            page.row = 0;
        }
        return page.y + height <= kAtlasSize;
    };
    if (pages_.empty() || !fits(pages_.back())) {
        if (pages_.size() >= kAtlasMaxPages) return {};
        TextureData texture = make_texture(kAtlasSize, kAtlasSize, PixelFormat::Alpha8);
        pages_.push_back({library.add(std::move(texture))});
    }
    Page& page = pages_.back();
    TextureData* texture = library.texture(page.texture);
    if (!texture) return {};
    const AtlasSlot slot{page.texture, page.x, page.y, glyph.width, glyph.height};
    for (int row = 0; row < glyph.height; ++row) {
        std::memcpy(&texture->bytes[static_cast<std::size_t>(slot.y + row) * kAtlasSize + static_cast<std::size_t>(slot.x)],
                    &glyph.alpha[static_cast<std::size_t>(row) * static_cast<std::size_t>(glyph.width)], static_cast<std::size_t>(glyph.width));
    }
    texture->updates.push_back({slot.y, slot.height});
    page.x += width;
    page.row = std::max(page.row, height);
    return slot;
}

FontId Fonts::find(const std::string& path, int size) const {
    const auto found = ids_.find({path, size});
    return found == ids_.end() ? 0 : found->second;
}

Result<FontId> Fonts::add(const std::string& path, int size, std::vector<std::uint8_t> bytes, std::string_view extension) {
    if (const FontId id = find(path, size)) return id;
    auto face = faces_.find(path);
    if (face == faces_.end()) {
        auto parsed = FontFace::parse(std::move(bytes), extension);
        if (!parsed) return std::unexpected{parsed.error()};
        face = faces_.emplace(path, std::move(*parsed)).first;
    }
    fonts_.push_back({face->second, face->second->metrics(size), {}});
    const auto id = static_cast<FontId>(fonts_.size());
    ids_.emplace(std::pair{path, size}, id);
    return id;
}

Result<FontId> Fonts::shadow(FontId id, const TextLayer& layer) {
    if (!valid(id)) return failure("no such font");
    const std::tuple key{id, layer.dx, layer.dy, layer.color};
    if (const auto found = styles_.find(key); found != styles_.end()) return found->second;
    if (fonts_[id - 1].layers.size() >= kMaxTextLayers) return failure("too many text layers");
    if (styles_.size() >= kMaxStyledFonts) return failure("too many styled fonts, create them once and reuse them");
    Font font = fonts_[id - 1];
    font.layers.push_back(layer);
    fonts_.push_back(std::move(font));
    const auto styled = static_cast<FontId>(fonts_.size());
    styles_.emplace(key, styled);
    return styled;
}

std::span<const TextLayer> Fonts::layers(FontId id) const {
    if (!valid(id)) return {};
    return fonts_[id - 1].layers;
}

std::size_t Fonts::cached_bytes() const {
    std::size_t total = 0;
    for (const Cached& entry : cache_) total += entry.composed.bytes() + entry.text.size();
    return total;
}

void Fonts::paint(Library& library, TextureId target, FontId id, std::string_view text, int x, int y, const TextColor& color) {
    if (!valid(id)) return;
    const std::span<const TextLayer> effects = layers(id);
    if (!effects.empty()) {
        const auto found = std::find_if(cache_.begin(), cache_.end(), [&](const Cached& entry) { return entry.font == id && entry.color == color && entry.text == text; });
        if (found != cache_.end()) {
            std::rotate(cache_.begin(), found, found + 1);
            if (TextureData* canvas = library.texture(target)) cache_.front().composed.blit(*canvas, x, y);
            return;
        }
    }
    std::vector<GlyphQuad> quads;
    layout(library, id, text, 0, 0, quads);
    TextureData* canvas = library.texture(target);
    if (!canvas) return;
    if (!effects.empty()) {
        if (auto composed = compose_text(library, quads, effects, color)) {
            if (cache_.size() >= kTextCacheEntries) cache_.pop_back();
            cache_.insert(cache_.begin(), {id, color, std::string{text}, std::move(*composed)});
            cache_.front().composed.blit(*canvas, x, y);
            return;
        }
        for (const TextLayer& layer : effects) draw_glyphs(library, *canvas, quads, x + layer.dx, y + layer.dy, layer.color);
    }
    draw_glyphs(library, *canvas, quads, x, y, color);
}

int Fonts::line_height(FontId id) const { return valid(id) ? fonts_[id - 1].metrics.line_height() : 0; }

TextSize Fonts::measure(FontId id, std::string_view text) const {
    if (!valid(id)) return {};
    const Font& font = fonts_[id - 1];
    int cursor = 0, widest = 0, lines = 1;
    walk(
        *font.face, font.metrics, text, [&](std::uint32_t, int advance) { widest = std::max(widest, cursor += advance); },
        [&] {
            cursor = 0;
            ++lines;
        });
    return {widest, lines * font.metrics.line_height()};
}

const Fonts::Glyph& Fonts::glyph(Library& library, const Font& font, std::uint32_t codepoint) {
    const std::tuple key{font.face.get(), font.metrics.source, codepoint};
    if (const auto found = glyphs_.find(key); found != glyphs_.end()) return found->second;
    const GlyphBitmap bitmap = font.face->rasterize(font.metrics, codepoint);
    return glyphs_.emplace(key, Glyph{atlas_.add(library, bitmap), bitmap.left, bitmap.top}).first->second;
}

void Fonts::layout(Library& library, FontId id, std::string_view text, int x, int y, std::vector<GlyphQuad>& out) {
    if (!valid(id)) return;
    const Font& font = fonts_[id - 1];
    const int scale = font.metrics.scale;
    int cursor = x, baseline = y + font.metrics.ascent * scale;
    walk(
        *font.face, font.metrics, text,
        [&](std::uint32_t codepoint, int advance) {
            const Glyph& g = glyph(library, font, codepoint);
            if (g.slot.texture) {
                constexpr float kTexel = 1.0f / kAtlasSize;
                out.push_back({g.slot.texture, static_cast<float>(cursor + g.left * scale), static_cast<float>(baseline - g.top * scale),
                               static_cast<float>(g.slot.width * scale), static_cast<float>(g.slot.height * scale),
                               static_cast<float>(g.slot.x) * kTexel, static_cast<float>(g.slot.y) * kTexel,
                               static_cast<float>(g.slot.x + g.slot.width) * kTexel, static_cast<float>(g.slot.y + g.slot.height) * kTexel});
            }
            cursor += advance;
        },
        [&] {
            cursor = x;
            baseline += font.metrics.line_height();
        });
}

}
