#pragma once

#include <cstdint>

#include "wren.hpp"

#include "musa-engine/math/vec.hpp"

namespace musa::script {

struct VecBox {
    std::uint32_t magic;
    std::uint32_t lanes;
    float values[4];
};

inline constexpr std::uint32_t kVecMagic = 0x4d555356u;

WrenForeignMethodFn bind_method(WrenVM* vm, const char* module, const char* class_name, bool is_static, const char* signature);
WrenForeignClassMethods bind_class(WrenVM* vm, const char* module, const char* class_name);

bool read_vec(WrenVM* vm, int slot, int& lanes, math::f32x4& out);
void make_vec(WrenVM* vm, int destination, int scratch, int lanes, math::f32x4 value);

}
