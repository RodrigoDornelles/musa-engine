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
}

}
