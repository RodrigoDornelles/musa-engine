#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "wren.hpp"

#include "musa-engine/common/math/vec.hpp"

namespace musa::script {

struct VecBox {
    std::uint32_t magic;
    std::uint32_t lanes;
    float values[4];
};

inline constexpr std::uint32_t kVecMagic = 0x4d555356u;

struct Table {
    std::map<std::string, WrenForeignMethodFn, std::less<>> entries;

    void add(bool is_static, std::string_view cls, std::string_view signature, WrenForeignMethodFn fn) {
        entries.emplace(std::string{is_static ? "s:" : "i:"} + std::string{cls} + "." + std::string{signature}, fn);
    }
};

void vec_allocate(WrenVM* vm);

void register_vec(Table& table);
void register_engine(Table& table);
void register_random(Table& table);
void register_input(Table& table);
void register_i18n(Table& table);
void register_multiplayer(Table& table);
void register_model(Table& table);
void register_texture(Table& table);
void register_load(Table& table);
void register_scatter(Table& table);
void register_draw(Table& table);
void register_terrain(Table& table);
void register_shader(Table& table);
void register_wind(Table& table);
void register_particles(Table& table);
void register_canvas(Table& table);
void register_text(Table& table);
void register_system(Table& table);
void register_audio(Table& table);
void register_physics(Table& table);

WrenForeignMethodFn bind_method(WrenVM* vm, const char* module, const char* class_name, bool is_static, const char* signature);
WrenForeignClassMethods bind_class(WrenVM* vm, const char* module, const char* class_name);

bool read_vec(WrenVM* vm, int slot, int& lanes, math::f32x4& out);
void make_vec(WrenVM* vm, int destination, int scratch, int lanes, math::f32x4 value);

}
