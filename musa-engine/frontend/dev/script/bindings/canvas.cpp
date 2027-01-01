#include <cmath>

#include "common.hpp"

namespace musa::script {

namespace {

constexpr int kCanvasMaxSide = 1024;

assets::TextureData* require_canvas(WrenVM* vm, int slot) {
    double id = 0;
    if (!require_number(vm, slot, id)) return nullptr;
    assets::TextureData* texture = id >= 1 && id < 4.0e9 ? vm_of(vm).host().library.texture(static_cast<assets::TextureId>(id)) : nullptr;
    if (!texture || !texture->revision) {
        fail(vm, "no such canvas");
        return nullptr;
    }
    return texture;
}

bool require_pixel(WrenVM* vm, int slot, int& out) {
    double value = 0;
    if (!require_number(vm, slot, value)) return false;
    if (!(value > -1.0e6 && value < 1.0e6)) {
        fail(vm, "canvas coordinates must be finite");
        return false;
    }
    out = static_cast<int>(std::floor(value));
    return true;
}

void require_channels(const Vec4& color, unsigned (&out)[4]) {
    for (int i = 0; i < 4; ++i) out[i] = static_cast<unsigned>(math::clamp(color[i], 0.0f, 1.0f) * 255.0f + 0.5f);
}

void canvas_create(WrenVM* vm) {
    double width = 0, height = 0;
    if (!require_number(vm, 1, width) || !require_number(vm, 2, height)) return;
    const auto side = [](double v) { return v >= 1 && v <= kCanvasMaxSide && v == std::floor(v) && (static_cast<int>(v) & (static_cast<int>(v) - 1)) == 0; };
    if (!side(width) || !side(height)) return fail(vm, "canvas sides must be powers of two up to 1024");
    assets::TextureData texture = assets::make_texture(static_cast<int>(width), static_cast<int>(height), assets::PixelFormat::Rgb565);
    texture.smooth = true;
    texture.mipmap = false;
    texture.clamp = true;
    texture.revision = 1;
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().library.add(std::move(texture)));
}

void canvas_rect(WrenVM* vm) {
    assets::TextureData* texture = require_canvas(vm, 1);
    int x = 0, y = 0, width = 0, height = 0;
    Vec4 color;
    if (!texture || !require_pixel(vm, 2, x) || !require_pixel(vm, 3, y) || !require_pixel(vm, 4, width) || !require_pixel(vm, 5, height) || !require_color(vm, 6, color)) return;
    unsigned c[4];
    require_channels(color, c);
    texture->blend(x, y, width, height, c[0], c[1], c[2], c[3]);
    ++texture->revision;
}

void canvas_clear(WrenVM* vm) {
    assets::TextureData* texture = require_canvas(vm, 1);
    Vec4 color;
    if (!texture || !require_color(vm, 2, color)) return;
    unsigned c[4];
    require_channels(color, c);
    texture->blend(0, 0, texture->width, texture->height, c[0], c[1], c[2], 255);
    ++texture->revision;
}

void canvas_text(WrenVM* vm) {
    double canvas = 0, font = 0;
    std::string text;
    int x = 0, y = 0;
    Vec4 color;
    if (!require_number(vm, 2, font) || !require_text(vm, 3, text) || !require_pixel(vm, 4, x) || !require_pixel(vm, 5, y) || !require_color(vm, 6, color)) return;
    Host& host = vm_of(vm).host();
    if (!(font >= 1 && font <= 0xFFFFFF) || !host.fonts.valid(static_cast<assets::FontId>(font))) return fail(vm, "no such font");
    if (!require_number(vm, 1, canvas)) return;
    std::vector<assets::GlyphQuad> quads;
    host.fonts.layout(host.library, static_cast<assets::FontId>(font), text, x, y, quads);
    assets::TextureData* texture = require_canvas(vm, 1);
    if (!texture) return;
    unsigned c[4];
    require_channels(color, c);
    for (const assets::GlyphQuad& quad : quads) {
        const assets::TextureData* atlas = host.library.texture(quad.texture);
        if (!atlas) continue;
        const int u = static_cast<int>(std::lround(quad.u0 * assets::kAtlasSize)), v = static_cast<int>(std::lround(quad.v0 * assets::kAtlasSize));
        const int width = static_cast<int>(std::lround((quad.u1 - quad.u0) * assets::kAtlasSize)), height = static_cast<int>(std::lround((quad.v1 - quad.v0) * assets::kAtlasSize));
        if (width <= 0 || height <= 0) continue;
        const int scale = std::max(1, static_cast<int>(std::lround(quad.width / static_cast<float>(width))));
        const int left = static_cast<int>(quad.x), top = static_cast<int>(quad.y);
        for (int row = 0; row < height; ++row) {
            const std::uint8_t* line = &atlas->bytes[static_cast<std::size_t>(v + row) * assets::kAtlasSize + static_cast<std::size_t>(u)];
            for (int column = 0, end = 0; column < width; column = end) {
                const std::uint8_t coverage = line[column];
                for (end = column + 1; end < width && line[end] == coverage;) ++end;
                if (coverage) texture->blend(left + column * scale, top + row * scale, (end - column) * scale, scale, c[0], c[1], c[2], (coverage * c[3] + 127) / 255);
            }
        }
    }
    ++texture->revision;
}

}

void register_canvas(Table& table) {
    table.add(true, "Canvas", "create_(_,_)", canvas_create);
    table.add(true, "Canvas", "clear_(_,_)", canvas_clear);
    table.add(true, "Canvas", "rect_(_,_,_,_,_,_)", canvas_rect);
    table.add(true, "Canvas", "text_(_,_,_,_,_,_)", canvas_text);
}

}
