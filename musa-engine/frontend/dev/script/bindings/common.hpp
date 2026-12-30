#pragma once

#include "bindings.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <string_view>

#include "musa-engine/backend/assets/bake.hpp"
#include "musa-engine/backend/formats/models/glb.hpp"
#include "musa-engine/backend/assets/procedural.hpp"
#include "musa-engine/backend/assets/simplify.hpp"
#include "musa-engine/common/io/files.hpp"
#include "musa-engine/common/math/mat4.hpp"
#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"
#include "musa-engine/backend/render/shaders/shader_source.hpp"
#include "musa-engine/frontend/dev/script/vm.hpp"
#include "musa-engine/domain/world/particles.hpp"
#include "musa-engine/domain/world/shadow.hpp"

namespace musa::script {

using math::f32x4;
using math::Vec3;
using math::Vec4;

inline Vm& vm_of(WrenVM* vm) { return *static_cast<Vm*>(wrenGetUserData(vm)); }

inline void fail(WrenVM* vm, const std::string& message) {
    wrenEnsureSlots(vm, 1);
    wrenSetSlotString(vm, 0, message.c_str());
    wrenAbortFiber(vm, 0);
}

inline f32x4 masked(f32x4 value, int lanes) {
    const math::i32x4 keep{-1, -1, lanes > 2 ? -1 : 0, lanes > 3 ? -1 : 0};
    return __builtin_bit_cast(f32x4, __builtin_bit_cast(math::i32x4, value) & keep);
}

template <class T>
inline bool require_vec(WrenVM* vm, int slot, int lanes, T& out) {
    int found = 0;
    f32x4 value;
    if (!read_vec(vm, slot, found, value) || found != lanes) {
        fail(vm, "expected a Vec" + std::to_string(lanes));
        return false;
    }
    out = T{value};
    return true;
}

inline bool require_number(WrenVM* vm, int slot, double& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_NUM) {
        fail(vm, "expected a number");
        return false;
    }
    out = wrenGetSlotDouble(vm, slot);
    return true;
}

inline bool require_text(WrenVM* vm, int slot, std::string& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_STRING) {
        fail(vm, "expected a string");
        return false;
    }
    out = wrenGetSlotString(vm, slot);
    return true;
}

inline bool require_format(WrenVM* vm, int slot, assets::PixelFormat& out) {
    double value = 0;
    if (!require_number(vm, slot, value)) return false;
    if (value < 0 || value > 2) {
        fail(vm, "unknown pixel format");
        return false;
    }
    out = static_cast<assets::PixelFormat>(static_cast<int>(value));
    return true;
}


inline bool require_color(WrenVM* vm, int slot, Vec4& out) { return require_vec(vm, slot, 4, out); }

inline world::Scatter* scatter_at(WrenVM* vm, int slot) {
    double id = 0;
    if (!require_number(vm, slot, id)) return nullptr;
    auto& all = vm_of(vm).host().scatters;
    if (id < 0 || id >= static_cast<double>(all.size())) {
        fail(vm, "no such scatter");
        return nullptr;
    }
    return all[static_cast<std::size_t>(id)].get();
}


inline Result<std::filesystem::path> resolve(Host& host, const std::string& relative) {
    const std::filesystem::path path{relative};
    if (path.is_absolute()) return failure("absolute paths are not allowed: " + relative);
    for (const auto& part : path) {
        if (part == "..") return failure("paths cannot leave the game folder: " + relative);
    }
    return host.root / path;
}


inline bool read_numbers(WrenVM* vm, int slot, std::vector<double>& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_LIST) {
        fail(vm, "expected a list of numbers");
        return false;
    }
    const int count = wrenGetListCount(vm, slot);
    wrenEnsureSlots(vm, slot + 2);
    for (int i = 0; i < count; ++i) {
        wrenGetListElement(vm, slot, i, slot + 1);
        double value = 0;
        if (!require_number(vm, slot + 1, value)) return false;
        out.push_back(value);
    }
    return true;
}

inline const world::Wind* wind_at_index(WrenVM* vm, double id) {
    const auto& all = vm_of(vm).host().winds;
    return id >= 0 && id < static_cast<double>(all.size()) ? &all[static_cast<std::size_t>(id)] : nullptr;
}

}
