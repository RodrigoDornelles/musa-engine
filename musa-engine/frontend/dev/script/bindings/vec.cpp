#include "common.hpp"

namespace musa::script {

namespace {

std::string vec_text(const VecBox& box) {
    std::string out = "Vec" + std::to_string(box.lanes) + "(";
    for (std::uint32_t i = 0; i < box.lanes; ++i) {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, i ? ", %g" : "%g", static_cast<double>(box.values[i]));
        out += buffer;
    }
    return out + ")";
}

template <int Component>
void vec_get(WrenVM* vm) {
    int lanes;
    f32x4 v;
    if (!read_vec(vm, 0, lanes, v)) return fail(vm, "not a vector");
    if (Component >= lanes) return fail(vm, "vector has no such component");
    wrenSetSlotDouble(vm, 0, static_cast<double>(v[Component]));
}

template <int Component>
void vec_set(WrenVM* vm) {
    auto* box = static_cast<VecBox*>(wrenGetSlotForeign(vm, 0));
    double value = 0;
    if (!require_number(vm, 1, value)) return;
    if (Component >= static_cast<int>(box->lanes)) return fail(vm, "vector has no such component");
    box->values[Component] = static_cast<float>(value);
    wrenSetSlotDouble(vm, 0, value);
}


struct Operands {
    int lanes = 0;
    f32x4 a{};
    f32x4 b{};
    bool b_is_scalar = false;
    float scalar = 0;
};

bool read_operands(WrenVM* vm, Operands& ops, bool allow_scalar) {
    if (!read_vec(vm, 0, ops.lanes, ops.a)) {
        fail(vm, "not a vector");
        return false;
    }
    if (allow_scalar && wrenGetSlotType(vm, 1) == WREN_TYPE_NUM) {
        ops.b_is_scalar = true;
        ops.scalar = static_cast<float>(wrenGetSlotDouble(vm, 1));
        return true;
    }
    int other = 0;
    if (!read_vec(vm, 1, other, ops.b) || other != ops.lanes) {
        fail(vm, "vector sizes do not match");
        return false;
    }
    return true;
}

void vec_add(WrenVM* vm) {
    Operands o;
    if (read_operands(vm, o, false)) make_vec(vm, 0, 2, o.lanes, o.a + o.b);
}

void vec_sub(WrenVM* vm) {
    Operands o;
    if (read_operands(vm, o, false)) make_vec(vm, 0, 2, o.lanes, o.a - o.b);
}

void vec_mul(WrenVM* vm) {
    Operands o;
    if (!read_operands(vm, o, true)) return;
    make_vec(vm, 0, 2, o.lanes, o.b_is_scalar ? o.a * math::splat(o.scalar) : o.a * o.b);
}

void vec_div(WrenVM* vm) {
    int lanes;
    f32x4 a;
    double s = 0;
    if (!read_vec(vm, 0, lanes, a) || !require_number(vm, 1, s)) return;
    make_vec(vm, 0, 2, lanes, a * math::splat(1.0f / static_cast<float>(s)));
}

void vec_neg(WrenVM* vm) {
    int lanes;
    f32x4 a;
    if (!read_vec(vm, 0, lanes, a)) return fail(vm, "not a vector");
    make_vec(vm, 0, 2, lanes, masked(math::splat(0.0f) - a, lanes));
}

void vec_dot(WrenVM* vm) {
    Operands o;
    if (read_operands(vm, o, false)) wrenSetSlotDouble(vm, 0, static_cast<double>(math::horizontal_sum(o.a * o.b)));
}

void vec_cross(WrenVM* vm) {
    Operands o;
    if (!read_operands(vm, o, false)) return;
    if (o.lanes != 3) return fail(vm, "cross needs Vec3");
    make_vec(vm, 0, 2, 3, math::cross(Vec3{o.a}, Vec3{o.b}).lanes);
}

void vec_length(WrenVM* vm) {
    int lanes;
    f32x4 a;
    if (!read_vec(vm, 0, lanes, a)) return fail(vm, "not a vector");
    wrenSetSlotDouble(vm, 0, static_cast<double>(__builtin_sqrtf(math::horizontal_sum(a * a))));
}

void vec_length_squared(WrenVM* vm) {
    int lanes;
    f32x4 a;
    if (!read_vec(vm, 0, lanes, a)) return fail(vm, "not a vector");
    wrenSetSlotDouble(vm, 0, static_cast<double>(math::horizontal_sum(a * a)));
}

void vec_normalized(WrenVM* vm) {
    int lanes;
    f32x4 a;
    if (!read_vec(vm, 0, lanes, a)) return fail(vm, "not a vector");
    const float len = __builtin_sqrtf(math::horizontal_sum(a * a));
    make_vec(vm, 0, 2, lanes, len > 0.0f ? a * math::splat(1.0f / len) : math::splat(0.0f));
}

void vec_lerp(WrenVM* vm) {
    int lanes, other;
    f32x4 a, b;
    double t = 0;
    if (!read_vec(vm, 0, lanes, a) || !read_vec(vm, 1, other, b) || other != lanes) return fail(vm, "vector sizes do not match");
    if (!require_number(vm, 2, t)) return;
    make_vec(vm, 0, 3, lanes, a + (b - a) * math::splat(static_cast<float>(t)));
}

void vec_to_string(WrenVM* vm) {
    const auto* box = static_cast<VecBox*>(wrenGetSlotForeign(vm, 0));
    wrenSetSlotString(vm, 0, vec_text(*box).c_str());
}

void math_sin(WrenVM* vm) {
    double x = 0;
    if (require_number(vm, 1, x)) wrenSetSlotDouble(vm, 0, math::sin(x));
}

void math_cos(WrenVM* vm) {
    double x = 0;
    if (require_number(vm, 1, x)) wrenSetSlotDouble(vm, 0, math::cos(x));
}


}

void vec_allocate(WrenVM* vm) {
    const int lanes = static_cast<int>(wrenGetSlotCount(vm)) - 1;
    float values[4] = {};
    for (int i = 0; i < lanes; ++i) {
        double v = 0;
        if (!require_number(vm, i + 1, v)) return;
        values[i] = static_cast<float>(v);
    }
    auto* box = static_cast<VecBox*>(wrenSetSlotNewForeign(vm, 0, 0, sizeof(VecBox)));
    box->magic = kVecMagic;
    box->lanes = static_cast<std::uint32_t>(lanes);
    std::memcpy(box->values, values, sizeof values);
}

bool read_vec(WrenVM* vm, int slot, int& lanes, f32x4& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_FOREIGN) return false;
    const auto* box = static_cast<const VecBox*>(wrenGetSlotForeign(vm, slot));
    if (box->magic != kVecMagic) return false;
    lanes = static_cast<int>(box->lanes);
    std::memcpy(&out, box->values, sizeof out);
    return true;
}

void make_vec(WrenVM* vm, int destination, int scratch, int lanes, f32x4 value) {
    wrenEnsureSlots(vm, std::max(destination, scratch) + 1);
    static constexpr const char* kNames[] = {"Vec2", "Vec3", "Vec4"};
    wrenGetVariable(vm, "musa", kNames[lanes - 2], scratch);
    auto* box = static_cast<VecBox*>(wrenSetSlotNewForeign(vm, destination, scratch, sizeof(VecBox)));
    box->magic = kVecMagic;
    box->lanes = static_cast<std::uint32_t>(lanes);
    value = masked(value, lanes);
    std::memcpy(box->values, &value, sizeof value);
}

void register_vec(Table& table) {
    for (std::string_view cls : {"Vec2", "Vec3", "Vec4"}) {
        table.add(false, cls, "x", vec_get<0>);
        table.add(false, cls, "y", vec_get<1>);
        table.add(false, cls, "z", vec_get<2>);
        table.add(false, cls, "w", vec_get<3>);
        table.add(false, cls, "x=(_)", vec_set<0>);
        table.add(false, cls, "y=(_)", vec_set<1>);
        table.add(false, cls, "z=(_)", vec_set<2>);
        table.add(false, cls, "w=(_)", vec_set<3>);
        table.add(false, cls, "+(_)", vec_add);
        table.add(false, cls, "-(_)", vec_sub);
        table.add(false, cls, "*(_)", vec_mul);
        table.add(false, cls, "/(_)", vec_div);
        table.add(false, cls, "-", vec_neg);
        table.add(false, cls, "dot(_)", vec_dot);
        table.add(false, cls, "cross(_)", vec_cross);
        table.add(false, cls, "length", vec_length);
        table.add(false, cls, "lengthSquared", vec_length_squared);
        table.add(false, cls, "normalized", vec_normalized);
        table.add(false, cls, "lerp(_,_)", vec_lerp);
        table.add(false, cls, "toString", vec_to_string);
    }
    table.add(true, "Math", "sin(_)", math_sin);
    table.add(true, "Math", "cos(_)", math_cos);
}

}
