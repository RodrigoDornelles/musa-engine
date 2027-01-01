#include "common.hpp"

#include <cmath>

#include "musa-engine/backend/graphics/text.hpp"

namespace musa::script {

namespace {

constexpr int kMaxShadowOffset = 64;

bool require_font(WrenVM* vm, int slot, assets::FontId& out) {
    double id = 0;
    if (!require_number(vm, slot, id)) return false;
    if (!(id >= 1) || id > 0xFFFFFF || !vm_of(vm).host().fonts.valid(static_cast<assets::FontId>(id))) {
        fail(vm, "no such font");
        return false;
    }
    out = static_cast<assets::FontId>(id);
    return true;
}

bool require_size(WrenVM* vm, int slot, int& out) {
    double size = 0;
    if (!require_number(vm, slot, size)) return false;
    if (!(size >= assets::kMinFontSize && size <= assets::kMaxFontSize)) {
        fail(vm, "font size must be " + std::to_string(assets::kMinFontSize) + ".." + std::to_string(assets::kMaxFontSize));
        return false;
    }
    out = static_cast<int>(size);
    return true;
}

void font_default(WrenVM* vm) {
    int size = 0;
    if (!require_size(vm, 1, size)) return;
    assets::Fonts& fonts = vm_of(vm).host().fonts;
    assets::FontId id = fonts.find("", size);
    if (!id) {
        const auto bytes = assets::default_font_bytes();
        auto added = fonts.add("", size, {bytes.begin(), bytes.end()}, ".ttf");
        if (!added) return fail(vm, "default font: " + added.error());
        id = *added;
    }
    wrenSetSlotDouble(vm, 0, id);
}

void font_load(WrenVM* vm) {
    std::string relative;
    int size = 0;
    if (!require_text(vm, 1, relative) || !require_size(vm, 2, size)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    const std::string key = path->lexically_normal().generic_string();
    if (const assets::FontId id = host.fonts.find(key, size)) return wrenSetSlotDouble(vm, 0, id);
    auto bytes = read_file(*path);
    if (!bytes) return fail(vm, bytes.error());
    std::string extension = path->extension().string();
    for (char& c : extension) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    auto added = host.fonts.add(key, size, std::move(*bytes), extension);
    if (!added) return fail(vm, relative + ": " + added.error());
    wrenSetSlotDouble(vm, 0, *added);
}

void font_shadow(WrenVM* vm) {
    assets::FontId id = 0;
    double dx = 0, dy = 0;
    Vec4 color;
    if (!require_font(vm, 1, id) || !require_number(vm, 2, dx) || !require_number(vm, 3, dy) || !require_color(vm, 4, color)) return;
    if (!(std::abs(dx) <= kMaxShadowOffset && std::abs(dy) <= kMaxShadowOffset)) return fail(vm, "shadow offset must be within " + std::to_string(kMaxShadowOffset) + " pixels");
    assets::TextLayer layer{static_cast<int>(std::floor(dx)), static_cast<int>(std::floor(dy)), {}};
    for (int i = 0; i < 4; ++i) layer.color[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(math::clamp(color[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    auto styled = vm_of(vm).host().fonts.shadow(id, layer);
    if (!styled) return fail(vm, styled.error());
    wrenSetSlotDouble(vm, 0, *styled);
}

void font_width(WrenVM* vm) {
    assets::FontId id = 0;
    std::string text;
    if (!require_font(vm, 1, id) || !require_text(vm, 2, text)) return;
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().fonts.measure(id, text).width);
}

void font_height(WrenVM* vm) {
    assets::FontId id = 0;
    std::string text;
    if (!require_font(vm, 1, id) || !require_text(vm, 2, text)) return;
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().fonts.measure(id, text).height);
}

void font_line_height(WrenVM* vm) {
    assets::FontId id = 0;
    if (!require_font(vm, 1, id)) return;
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().fonts.line_height(id));
}

void draw_text(WrenVM* vm) {
    assets::FontId id = 0;
    std::string text;
    double x = 0, y = 0;
    Vec4 color;
    if (!require_font(vm, 1, id) || !require_text(vm, 2, text) || !require_number(vm, 3, x) || !require_number(vm, 4, y) || !require_color(vm, 5, color)) return;
    if (!(std::abs(x) < 100000.0 && std::abs(y) < 100000.0)) return;
    Host& host = vm_of(vm).host();
    std::vector<assets::GlyphQuad> quads;
    host.fonts.layout(host.library, id, text, static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), quads);
    for (const assets::TextLayer& layer : host.fonts.layers(id)) {
        std::vector<assets::GlyphQuad> shifted = quads;
        for (assets::GlyphQuad& quad : shifted) {
            quad.x += static_cast<float>(layer.dx);
            quad.y += static_cast<float>(layer.dy);
        }
        constexpr float kUnit = 1.0f / 255.0f;
        graphics::append_text(host.scene, shifted, Vec4{layer.color[0] * kUnit, layer.color[1] * kUnit, layer.color[2] * kUnit, layer.color[3] * kUnit});
    }
    graphics::append_text(host.scene, quads, color);
}

void screen_high(WrenVM* vm) { wrenSetSlotBool(vm, 0, vm_of(vm).host().high_quality); }

void screen_set_high(WrenVM* vm) {
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_BOOL) return fail(vm, "expected a bool");
    vm_of(vm).host().high_quality = wrenGetSlotBool(vm, 1);
}

void screen_width(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().scene.width); }

void screen_height(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().scene.height); }

}

void register_text(Table& table) {
        table.add(true, "Font", "default_(_)", font_default);
        table.add(true, "Font", "load_(_,_)", font_load);
        table.add(true, "Font", "shadow_(_,_,_,_)", font_shadow);
        table.add(true, "Font", "width_(_,_)", font_width);
        table.add(true, "Font", "height_(_,_)", font_height);
        table.add(true, "Font", "lineHeight_(_)", font_line_height);
        table.add(true, "Draw", "text_(_,_,_,_,_)", draw_text);
        table.add(true, "Screen", "width", screen_width);
        table.add(true, "Screen", "height", screen_height);
        table.add(true, "Screen", "high_", screen_high);
        table.add(true, "Screen", "high_=(_)", screen_set_high);
}

}
