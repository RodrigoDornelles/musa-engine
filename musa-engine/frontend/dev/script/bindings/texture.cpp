#include "common.hpp"

namespace musa::script {

namespace {

void texture_checker(WrenVM* vm) {
    double size = 0, cell = 0;
    Vec4 a, b;
    assets::PixelFormat format;
    if (!require_number(vm, 1, size) || !require_number(vm, 2, cell) || !require_color(vm, 3, a) || !require_color(vm, 4, b) || !require_format(vm, 5, format)) return;
    if (size < 1 || size > 1024 || cell < 1) return fail(vm, "texture size must be 1..1024");
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().library.add(assets::build_checker(static_cast<int>(size), static_cast<int>(cell), a, b, format)));
}

void texture_noise(WrenVM* vm) {
    double size = 0, seed = 0, variation = 0;
    Vec4 base;
    assets::PixelFormat format;
    if (!require_number(vm, 1, size) || !require_number(vm, 2, seed) || !require_color(vm, 3, base) || !require_number(vm, 4, variation) || !require_format(vm, 5, format)) return;
    if (size < 1 || size > 1024) return fail(vm, "texture size must be 1..1024");
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().library.add(assets::build_noise(static_cast<int>(size), static_cast<std::uint64_t>(seed), base, static_cast<float>(variation), format)));
}

void texture_pixels(WrenVM* vm) {
    double width = 0, height = 0;
    if (!require_number(vm, 1, width) || !require_number(vm, 2, height)) return;
    const auto side = [](double v) { return v >= 1 && v <= 1024 && (static_cast<int>(v) & (static_cast<int>(v) - 1)) == 0 && v == static_cast<int>(v); };
    if (!side(width) || !side(height)) return fail(vm, "texture sides must be powers of two up to 1024");
    const int w = static_cast<int>(width), h = static_cast<int>(height);
    wrenEnsureSlots(vm, 5);
    if (wrenGetSlotType(vm, 3) != WREN_TYPE_LIST || wrenGetListCount(vm, 3) != w * h) return fail(vm, "pixels needs width * height colors");
    std::vector<std::uint8_t> rgba;
    rgba.reserve(static_cast<std::size_t>(w * h) * 4);
    bool opaque = true;
    for (int i = 0; i < w * h; ++i) {
        wrenGetListElement(vm, 3, i, 4);
        Vec4 color;
        if (!require_color(vm, 4, color)) return;
        for (int k = 0; k < 4; ++k) rgba.push_back(static_cast<std::uint8_t>(math::clamp(color[k], 0.0f, 1.0f) * 255.0f + 0.5f));
        opaque = opaque && rgba.back() == 255;
    }
    assets::TextureData texture = assets::convert_rgba8(rgba.data(), w, h, opaque ? assets::PixelFormat::Rgb565 : assets::PixelFormat::Rgba8888);
    texture.smooth = true;
    texture.mipmap = true;
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().library.add(std::move(texture)));
}

void texture_load(WrenVM* vm) {
    std::string relative;
    assets::PixelFormat format;
    if (!require_text(vm, 1, relative) || !require_format(vm, 2, format)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    auto bytes = read_file(*path);
    if (!bytes) return fail(vm, bytes.error());
    auto texture = assets::decode_image(*bytes, format);
    if (!texture) return fail(vm, relative + ": " + texture.error());
    wrenSetSlotDouble(vm, 0, host.library.add(std::move(*texture)));
}

}

void register_texture(Table& table) {
        table.add(true, "Texture", "checker_(_,_,_,_,_)", texture_checker);
        table.add(true, "Texture", "noise_(_,_,_,_,_)", texture_noise);
        table.add(true, "Texture", "load_(_,_)", texture_load);
        table.add(true, "Texture", "pixels_(_,_,_)", texture_pixels);
}

}
