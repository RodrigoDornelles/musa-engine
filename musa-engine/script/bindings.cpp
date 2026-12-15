#include "bindings.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <string_view>

#include "musa-engine/assets/bake.hpp"
#include "musa-engine/assets/glb.hpp"
#include "musa-engine/assets/procedural.hpp"
#include "musa-engine/assets/simplify.hpp"
#include "musa-engine/core/files.hpp"
#include "musa-engine/math/mat4.hpp"
#include "musa-engine/math/random.hpp"
#include "musa-engine/math/trig.hpp"
#include "musa-engine/render/shader_source.hpp"
#include "musa-engine/script/vm.hpp"
#include "musa-engine/world/particles.hpp"
#include "musa-engine/world/shadow.hpp"

namespace musa::script {

using math::f32x4;
using math::Vec3;
using math::Vec4;

namespace {

Vm& vm_of(WrenVM* vm) { return *static_cast<Vm*>(wrenGetUserData(vm)); }

void fail(WrenVM* vm, const std::string& message) {
    wrenEnsureSlots(vm, 1);
    wrenSetSlotString(vm, 0, message.c_str());
    wrenAbortFiber(vm, 0);
}

f32x4 masked(f32x4 value, int lanes) {
    const math::i32x4 keep{-1, -1, lanes > 2 ? -1 : 0, lanes > 3 ? -1 : 0};
    return __builtin_bit_cast(f32x4, __builtin_bit_cast(math::i32x4, value) & keep);
}

template <class T>
bool require_vec(WrenVM* vm, int slot, int lanes, T& out) {
    int found = 0;
    f32x4 value;
    if (!read_vec(vm, slot, found, value) || found != lanes) {
        fail(vm, "expected a Vec" + std::to_string(lanes));
        return false;
    }
    out = T{value};
    return true;
}

bool require_number(WrenVM* vm, int slot, double& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_NUM) {
        fail(vm, "expected a number");
        return false;
    }
    out = wrenGetSlotDouble(vm, slot);
    return true;
}

bool require_text(WrenVM* vm, int slot, std::string& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_STRING) {
        fail(vm, "expected a string");
        return false;
    }
    out = wrenGetSlotString(vm, slot);
    return true;
}

bool require_format(WrenVM* vm, int slot, assets::PixelFormat& out) {
    double value = 0;
    if (!require_number(vm, slot, value)) return false;
    if (value < 0 || value > 2) {
        fail(vm, "unknown pixel format");
        return false;
    }
    out = static_cast<assets::PixelFormat>(static_cast<int>(value));
    return true;
}

bool require_color(WrenVM* vm, int slot, Vec4& out) { return require_vec(vm, slot, 4, out); }

std::string vec_text(const VecBox& box) {
    std::string out = "Vec" + std::to_string(box.lanes) + "(";
    for (std::uint32_t i = 0; i < box.lanes; ++i) {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, i ? ", %g" : "%g", static_cast<double>(box.values[i]));
        out += buffer;
    }
    return out + ")";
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

world::Scatter* scatter_at(WrenVM* vm, int slot) {
    double id = 0;
    if (!require_number(vm, slot, id)) return nullptr;
    auto& all = vm_of(vm).host().scatters;
    if (id < 0 || id >= static_cast<double>(all.size())) {
        fail(vm, "no such scatter");
        return nullptr;
    }
    return all[static_cast<std::size_t>(id)].get();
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

void engine_log(WrenVM* vm) {
    std::string text;
    if (require_text(vm, 1, text) && vm_of(vm).host().log) vm_of(vm).host().log(text);
}

void random_seed(WrenVM* vm) {
    double v = 0;
    if (require_number(vm, 1, v)) vm_of(vm).host().random.reseed(static_cast<std::uint64_t>(static_cast<std::int64_t>(v)));
}

void random_unit(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().random.unit())); }

void random_range(WrenVM* vm) {
    double lo = 0, hi = 0;
    if (require_number(vm, 1, lo) && require_number(vm, 2, hi)) {
        wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().random.range(static_cast<float>(lo), static_cast<float>(hi))));
    }
}

void random_integer(WrenVM* vm) {
    double lo = 0, hi = 0;
    if (!require_number(vm, 1, lo) || !require_number(vm, 2, hi)) return;
    const auto span = static_cast<std::uint32_t>(hi - lo) + 1u;
    wrenSetSlotDouble(vm, 0, lo + static_cast<double>(vm_of(vm).host().random.next() % span));
}

void random_hash(WrenVM* vm) {
    double a = 0, b = 0;
    if (require_number(vm, 1, a) && require_number(vm, 2, b)) {
        wrenSetSlotDouble(vm, 0, static_cast<double>(math::Random::hash_unit(static_cast<std::int64_t>(a), static_cast<std::int64_t>(b))));
    }
}

void random_state(WrenVM* vm) {
    const std::uint64_t s = vm_of(vm).host().random.state();
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotDouble(vm, 1, static_cast<double>(s >> 32));
    wrenInsertInList(vm, 0, -1, 1);
    wrenSetSlotDouble(vm, 1, static_cast<double>(s & 0xffffffffu));
    wrenInsertInList(vm, 0, -1, 1);
}

void random_set_state(WrenVM* vm) {
    wrenEnsureSlots(vm, 3);
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_LIST || wrenGetListCount(vm, 1) != 2) return fail(vm, "Random.state needs the list it gave");
    wrenGetListElement(vm, 1, 0, 2);
    const auto hi = static_cast<std::uint64_t>(wrenGetSlotDouble(vm, 2));
    wrenGetListElement(vm, 1, 1, 2);
    const auto lo = static_cast<std::uint64_t>(wrenGetSlotDouble(vm, 2));
    vm_of(vm).host().random.set_state((hi << 32) | lo);
}

bool player_and(WrenVM* vm, unsigned& player, double& second) {
    double p = 0;
    if (!require_number(vm, 1, p) || !require_number(vm, 2, second)) return false;
    if (p < 0 || p >= kMaxPlayers) {
        fail(vm, "player out of range");
        return false;
    }
    player = static_cast<unsigned>(p);
    return true;
}

void input_held(WrenVM* vm) {
    unsigned p;
    double b;
    if (player_and(vm, p, b)) wrenSetSlotBool(vm, 0, vm_of(vm).host().input.pads[p].held(static_cast<unsigned>(b)));
}

void input_pressed(WrenVM* vm) {
    unsigned p;
    double b;
    if (!player_and(vm, p, b)) return;
    Host& host = vm_of(vm).host();
    wrenSetSlotBool(vm, 0, host.input.pads[p].held(static_cast<unsigned>(b)) && !host.previous_input.pads[p].held(static_cast<unsigned>(b)));
}

void input_released(WrenVM* vm) {
    unsigned p;
    double b;
    if (!player_and(vm, p, b)) return;
    Host& host = vm_of(vm).host();
    wrenSetSlotBool(vm, 0, !host.input.pads[p].held(static_cast<unsigned>(b)) && host.previous_input.pads[p].held(static_cast<unsigned>(b)));
}

void input_axis(WrenVM* vm) {
    unsigned p;
    double a;
    if (!player_and(vm, p, a)) return;
    if (a < 0 || a >= kAxisCount) return fail(vm, "axis out of range");
    wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().input.pads[p].axes[static_cast<unsigned>(a)]) / 32767.0);
}

void multiplayer_player_id(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().session.player_id()); }
void multiplayer_player_count(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().session.player_count()); }
void multiplayer_is_host(WrenVM* vm) { wrenSetSlotBool(vm, 0, vm_of(vm).host().session.is_host()); }
void multiplayer_state(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().session.state())); }
void multiplayer_listing(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().session.listing())); }
void multiplayer_room_count(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().session.rooms().size())); }
void multiplayer_refresh(WrenVM* vm) { vm_of(vm).host().session.refresh(); }
void multiplayer_leave(WrenVM* vm) { vm_of(vm).host().session.leave(); }

void multiplayer_room(WrenVM* vm) {
    double index = 0;
    if (!require_number(vm, 1, index)) return;
    const auto rooms = vm_of(vm).host().session.rooms();
    if (index < 0 || index >= static_cast<double>(rooms.size())) return fail(vm, "no such room");
    const net::RoomInfo& room = rooms[static_cast<std::size_t>(index)];
    wrenEnsureSlots(vm, 3);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotString(vm, 2, room.name.c_str());
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotString(vm, 2, room.region.c_str());
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotDouble(vm, 2, room.players);
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotDouble(vm, 2, room.capacity);
    wrenInsertInList(vm, 0, -1, 2);
    wrenSetSlotBool(vm, 2, room.joinable);
    wrenInsertInList(vm, 0, -1, 2);
}

void multiplayer_create_room(WrenVM* vm) {
    std::string name;
    double capacity = 0;
    if (require_text(vm, 1, name) && require_number(vm, 2, capacity)) vm_of(vm).host().session.create_room(name, static_cast<unsigned>(capacity));
}

void multiplayer_join_room(WrenVM* vm) {
    double index = 0;
    if (require_number(vm, 1, index)) vm_of(vm).host().session.join_room(static_cast<std::size_t>(index));
}

Result<std::filesystem::path> resolve(Host& host, const std::string& relative) {
    const std::filesystem::path path{relative};
    if (path.is_absolute()) return failure("absolute paths are not allowed: " + relative);
    for (const auto& part : path) {
        if (part == "..") return failure("paths cannot leave the game folder: " + relative);
    }
    return host.root / path;
}

void deliver_mesh(WrenVM* vm, Result<assets::MeshData> mesh) {
    if (!mesh) return fail(vm, mesh.error());
    wrenSetSlotDouble(vm, 0, vm_of(vm).host().library.add(std::move(*mesh)));
}

void model_cube(WrenVM* vm) {
    Vec3 half;
    Vec4 color;
    if (require_vec(vm, 1, 3, half) && require_color(vm, 2, color)) deliver_mesh(vm, assets::build_cube(half, color));
}

void model_grid(WrenVM* vm) {
    double v[6];
    for (int i = 0; i < 6; ++i) {
        if (!require_number(vm, i + 1, v[i])) return;
    }
    Vec4 color;
    double repeat = 0;
    if (!require_color(vm, 7, color) || !require_number(vm, 8, repeat)) return;
    deliver_mesh(vm, assets::build_grid(static_cast<unsigned>(v[0]), static_cast<unsigned>(v[1]), static_cast<float>(v[2]), static_cast<float>(v[3]),
                                        static_cast<float>(v[4]), static_cast<std::uint64_t>(v[5]), color, static_cast<float>(repeat)));
}

void model_sphere(WrenVM* vm) {
    double rings = 0, segments = 0, radius = 0;
    Vec4 color;
    if (require_number(vm, 1, rings) && require_number(vm, 2, segments) && require_number(vm, 3, radius) && require_color(vm, 4, color)) {
        deliver_mesh(vm, assets::build_sphere(static_cast<unsigned>(rings), static_cast<unsigned>(segments), static_cast<float>(radius), color));
    }
}

void model_mesh(WrenVM* vm) {
    wrenEnsureSlots(vm, 6);
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_LIST || wrenGetSlotType(vm, 2) != WREN_TYPE_LIST) return fail(vm, "mesh needs a list of Vec3 and a list of indices");
    Vec4 color;
    if (!require_color(vm, 3, color)) return;
    std::vector<Vec3> positions;
    const int vertex_count = wrenGetListCount(vm, 1);
    for (int i = 0; i < vertex_count; ++i) {
        wrenGetListElement(vm, 1, i, 4);
        Vec3 p;
        if (!require_vec(vm, 4, 3, p)) return;
        positions.push_back(p);
    }
    std::vector<std::uint16_t> indices;
    const int index_count = wrenGetListCount(vm, 2);
    for (int i = 0; i < index_count; ++i) {
        wrenGetListElement(vm, 2, i, 4);
        double value = 0;
        if (!require_number(vm, 4, value)) return;
        indices.push_back(static_cast<std::uint16_t>(value));
    }
    deliver_mesh(vm, assets::build_from_triangles(positions, indices, color));
}

void model_voxels(WrenVM* vm) {
    wrenEnsureSlots(vm, 8);
    double dims[4];
    for (int i = 0; i < 4; ++i) {
        if (!require_number(vm, 1 + i, dims[i])) return;
    }
    double shade = 0;
    if (!require_number(vm, 7, shade)) return;
    if (wrenGetSlotType(vm, 5) != WREN_TYPE_LIST || wrenGetSlotType(vm, 6) != WREN_TYPE_LIST) return fail(vm, "voxels need a list of cells and a list of colors");
    std::vector<std::uint8_t> cells;
    const int cell_count = wrenGetListCount(vm, 5);
    cells.reserve(static_cast<std::size_t>(cell_count));
    for (int i = 0; i < cell_count; ++i) {
        wrenGetListElement(vm, 5, i, 0);
        double value = 0;
        if (!require_number(vm, 0, value)) return;
        cells.push_back(static_cast<std::uint8_t>(value));
    }
    std::vector<Vec4> palette;
    const int color_count = wrenGetListCount(vm, 6);
    for (int i = 0; i < color_count; ++i) {
        wrenGetListElement(vm, 6, i, 0);
        Vec4 color;
        if (!require_color(vm, 0, color)) return;
        palette.push_back(color);
    }
    deliver_mesh(vm, assets::build_voxels(static_cast<unsigned>(dims[0]), static_cast<unsigned>(dims[1]), static_cast<unsigned>(dims[2]), static_cast<float>(dims[3]), cells, palette, static_cast<float>(shade)));
}

void model_release(WrenVM* vm) {
    double id = 0;
    if (require_number(vm, 1, id)) vm_of(vm).host().library.release(static_cast<assets::MeshId>(id));
}

void model_load(WrenVM* vm) {
    std::string relative, node;
    double height = 0;
    assets::ModelRequest request;
    if (!require_text(vm, 1, relative) || !require_text(vm, 2, node) || !require_number(vm, 3, height) || !require_format(vm, 4, request.texture_format)) return;
    request.node = node;
    request.height = static_cast<float>(height);
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    auto model = assets::load_model(*path, request);
    if (!model) return fail(vm, relative + ": " + model.error());
    const auto mesh = host.library.add(std::move(model->mesh));
    const assets::TextureId texture = model->texture ? host.library.add(std::move(*model->texture)) : 0;
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotDouble(vm, 1, mesh);
    wrenInsertInList(vm, 0, -1, 1);
    wrenSetSlotDouble(vm, 1, texture);
    wrenInsertInList(vm, 0, -1, 1);
}

void model_paint(WrenVM* vm) {
    double id = 0, leaves = 0;
    Vec4 color;
    if (!require_number(vm, 1, id) || !require_color(vm, 2, color) || !require_number(vm, 3, leaves)) return;
    assets::MeshData* mesh = vm_of(vm).host().library.mesh(static_cast<assets::MeshId>(id));
    if (!mesh) return fail(vm, "paint needs a loaded model");
    const auto to_byte = [](float v) { return static_cast<std::uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
    unsigned painted = 0;
    for (assets::Vertex& vertex : mesh->vertices) {
        const float r = vertex.color[0], g = vertex.color[1], b = vertex.color[2];
        const bool leaf = g > r + 10.0f && g > b + 10.0f;
        if (leaves != 0.0 ? !leaf : (r < g * 1.15f || r < b * 1.2f)) continue;
        vertex.color[0] = to_byte(color.x());
        vertex.color[1] = to_byte(color.y());
        vertex.color[2] = to_byte(color.z());
        ++painted;
    }
    wrenSetSlotDouble(vm, 0, static_cast<double>(painted));
}

void model_facet(WrenVM* vm) {
    double id = 0;
    if (!require_number(vm, 1, id)) return;
    assets::MeshData* mesh = vm_of(vm).host().library.mesh(static_cast<assets::MeshId>(id));
    if (!mesh) return fail(vm, "facet needs a loaded model");
    assets::orient_outward(*mesh);
    if (mesh->indices.size() <= assets::kMaxVertices) *mesh = assets::flatten(*mesh);
    wrenSetSlotDouble(vm, 0, static_cast<double>(mesh->vertices.size()));
}

void model_shade(WrenVM* vm) {
    double id = 0, floor = 0;
    if (!require_number(vm, 1, id) || !require_number(vm, 2, floor)) return;
    assets::MeshData* mesh = vm_of(vm).host().library.mesh(static_cast<assets::MeshId>(id));
    if (!mesh) return fail(vm, "shade needs a loaded model");
    assets::bake_height_shade(*mesh, static_cast<float>(floor));
}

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

std::uint64_t asset_key(unsigned kind, std::uint32_t id) { return (static_cast<std::uint64_t>(kind) << 32) | id; }

void load_model(WrenVM* vm) {
    std::string relative, node;
    double height = 0;
    assets::ModelRequest request;
    if (!require_text(vm, 1, relative) || !require_text(vm, 2, node) || !require_number(vm, 3, height) || !require_format(vm, 4, request.texture_format)) return;
    request.node = node;
    request.height = static_cast<float>(height);
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    const assets::MeshId mesh = host.library.reserve_mesh();
    const assets::TextureId texture = host.library.reserve_texture();
    Host* owner = &host;
    host.loader->submit([owner, file = *path, relative, request, mesh, texture]() -> Loader::Commit {
        auto model = std::make_shared<Result<assets::Model>>(assets::load_model(file, request));
        return [owner, model, relative, mesh, texture] {
            if (!*model) {
                if (owner->log) owner->log("load failed: " + relative + ": " + model->error());
                owner->failed_assets.insert(asset_key(0, mesh));
                return;
            }
            owner->library.fill(mesh, std::move((*model)->mesh));
            if ((*model)->texture) owner->library.fill(texture, std::move(*(*model)->texture));
        };
    });
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotDouble(vm, 1, mesh);
    wrenInsertInList(vm, 0, -1, 1);
    wrenSetSlotDouble(vm, 1, texture);
    wrenInsertInList(vm, 0, -1, 1);
}

void load_texture(WrenVM* vm) {
    std::string relative;
    assets::PixelFormat format;
    if (!require_text(vm, 1, relative) || !require_format(vm, 2, format)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    const assets::TextureId id = host.library.reserve_texture();
    Host* owner = &host;
    host.loader->submit([owner, file = *path, relative, format, id]() -> Loader::Commit {
        auto result = std::make_shared<Result<assets::TextureData>>(failure("unreadable"));
        if (auto bytes = read_file(file)) *result = assets::decode_image(*bytes, format);
        else *result = failure(bytes.error());
        return [owner, result, relative, id] {
            if (!*result) {
                if (owner->log) owner->log("load failed: " + relative + ": " + result->error());
                owner->failed_assets.insert(asset_key(1, id));
                return;
            }
            owner->library.fill(id, std::move(**result));
        };
    });
    wrenSetSlotDouble(vm, 0, id);
}

void load_shader(WrenVM* vm) {
    std::string relative;
    if (!require_text(vm, 1, relative)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    const assets::ShaderId id = host.library.reserve_shader();
    Host* owner = &host;
    host.loader->submit([owner, file = *path, relative, id]() -> Loader::Commit {
        auto result = std::make_shared<Result<assets::ShaderData>>(failure("unreadable"));
        if (auto text = read_text(file)) *result = render::split_shader(*text);
        else *result = failure(text.error());
        return [owner, result, relative, id] {
            if (!*result) {
                if (owner->log) owner->log("load failed: " + relative + ": " + result->error());
                owner->failed_assets.insert(asset_key(2, id));
                return;
            }
            owner->library.fill(id, std::move(**result));
        };
    });
    wrenSetSlotDouble(vm, 0, id);
}

void load_state(WrenVM* vm) {
    double kind = 0, id = 0;
    if (!require_number(vm, 1, kind) || !require_number(vm, 2, id)) return;
    Host& host = vm_of(vm).host();
    const auto k = static_cast<unsigned>(kind);
    const auto i = static_cast<std::uint32_t>(id);
    if (host.failed_assets.contains(asset_key(k, i))) return wrenSetSlotDouble(vm, 0, 2);
    const bool ready = k == 0 ? host.library.mesh(i) != nullptr : (k == 1 ? host.library.texture(i) != nullptr : host.library.shader(i) != nullptr);
    wrenSetSlotDouble(vm, 0, ready ? 1 : 0);
}

void load_total(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().loader->total()); }

void load_done(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().loader->done()); }

void load_workers(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().loader->workers()); }

void load_finish(WrenVM* vm) { vm_of(vm).host().loader->finish(); }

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

bool read_numbers(WrenVM* vm, int slot, std::vector<double>& out) {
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

void draw_hud(WrenVM* vm) {
    constexpr unsigned kDigits[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};
    render::Scene& scene = vm_of(vm).host().scene;
    assets::MeshData mesh;
    const float cx = 0.0075f, cy = 0.0133f;
    const auto number = [&](unsigned value, float x, float y, Vec4 color) {
        char text[12];
        const int length = std::snprintf(text, sizeof text, "%u", value);
        for (int d = 0; d < length; ++d) {
            const unsigned bits = kDigits[text[d] - '0'];
            for (int row = 0; row < 5; ++row) {
                for (int col = 0; col < 3; ++col) {
                    if (!(bits >> (14 - (row * 3 + col)) & 1u)) continue;
                    const float x0 = x + (static_cast<float>(d) * 4.0f + static_cast<float>(col)) * cx;
                    const float y0 = y - static_cast<float>(row) * cy;
                    const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
                    constexpr float kCorner[4][2] = {{0, 0}, {1, 0}, {1, -1}, {0, -1}};
                    for (const auto& c : kCorner) mesh.vertices.push_back(assets::make_vertex({x0 + c[0] * cx, y0 + c[1] * cy, 0}, {0, 1, 0}, 0, 0, color));
                    for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
                }
            }
        }
    };
    number(static_cast<unsigned>(scene.fps + 0.5f), -0.97f, 0.96f, Vec4{1.0f, 0.9f, 0.2f, 1});
    number(scene.instances, -0.97f, 0.86f, Vec4{0.3f, 0.95f, 1.0f, 1});
    scene.transients.push_back(std::move(mesh));
    render::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}

void draw_bar(WrenVM* vm) {
    double fraction = 0;
    if (!require_number(vm, 1, fraction)) return;
    fraction = std::clamp(fraction, 0.0, 1.0);
    assets::MeshData mesh;
    const auto quad = [&](float x0, float x1, float y0, float y1, Vec4 color) {
        const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
        const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y1, y1, y0, y0};
        for (int i = 0; i < 4; ++i) mesh.vertices.push_back(assets::make_vertex({xs[i], ys[i], 0}, {0, 1, 0}, 0, 0, color));
        for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
    };
    quad(-0.4f, 0.4f, -0.62f, -0.54f, Vec4{0.1f, 0.12f, 0.1f, 1.0f});
    quad(-0.39f, -0.39f + 0.78f * static_cast<float>(fraction), -0.61f, -0.55f, Vec4{0.45f, 0.85f, 0.35f, 1.0f});
    render::Scene& scene = vm_of(vm).host().scene;
    scene.transients.push_back(std::move(mesh));
    render::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}

void draw_vignette(WrenVM* vm) {
    double strength = 0;
    if (!require_number(vm, 1, strength)) return;
    constexpr unsigned kSegments = 24;
    constexpr float kRadius[3] = {0.62f, 1.0f, 1.5f};
    const float alpha[3] = {0.0f, static_cast<float>(strength) * 0.3f, static_cast<float>(strength)};
    assets::MeshData mesh;
    for (unsigned ring = 0; ring < 3; ++ring) {
        for (unsigned i = 0; i < kSegments; ++i) {
            const float a = static_cast<float>(i) / static_cast<float>(kSegments) * math::kTau;
            mesh.vertices.push_back(assets::make_vertex({math::cos(a) * kRadius[ring] * 1.25f, math::sin(a) * kRadius[ring], 0}, {0, 1, 0}, 0, 0, Vec4{0.02f, 0.05f, 0.03f, alpha[ring]}));
        }
    }
    for (unsigned ring = 0; ring < 2; ++ring) {
        for (unsigned i = 0; i < kSegments; ++i) {
            const unsigned j = (i + 1) % kSegments;
            const auto at = [&](unsigned r, unsigned k) { return static_cast<std::uint16_t>(r * kSegments + k); };
            for (std::uint16_t k : {at(ring, i), at(ring + 1, i), at(ring + 1, j), at(ring, i), at(ring + 1, j), at(ring, j)}) mesh.indices.push_back(k);
        }
    }
    render::Scene& scene = vm_of(vm).host().scene;
    scene.transients.push_back(std::move(mesh));
    render::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}

void terrain_set(WrenVM* vm) {
    double amplitude = 0, wavelength = 0, seed = 0, step = 0;
    if (!require_number(vm, 1, amplitude) || !require_number(vm, 2, wavelength) || !require_number(vm, 3, seed) || !require_number(vm, 4, step)) return;
    world::Terrain& terrain = vm_of(vm).host().terrain;
    terrain.amplitude = static_cast<float>(amplitude);
    terrain.wavelength = std::max(1.0f, static_cast<float>(wavelength));
    terrain.seed = static_cast<std::uint64_t>(static_cast<std::int64_t>(seed));
    terrain.step = static_cast<float>(step);
    vm_of(vm).host().scene.terrain = terrain.state();
}

void terrain_height(WrenVM* vm) {
    double x = 0, z = 0;
    if (!require_number(vm, 1, x) || !require_number(vm, 2, z)) return;
    wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().terrain.height(static_cast<float>(x), static_cast<float>(z))));
}

void draw_time(WrenVM* vm) {
    double t = 0;
    if (!require_number(vm, 1, t)) return;
    Host& host = vm_of(vm).host();
    host.scene.time = static_cast<float>(t);
    host.scene.terrain = host.terrain.state();
}

void draw_wind(WrenVM* vm) {
    Vec3 w;
    if (require_vec(vm, 1, 3, w)) vm_of(vm).host().scene.wind = w;
}

void shader_load(WrenVM* vm) {
    std::string relative;
    if (!require_text(vm, 1, relative)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    auto text = read_text(*path);
    if (!text) return fail(vm, text.error());
    auto data = render::split_shader(*text);
    if (!data) return fail(vm, relative + ": " + data.error());
    wrenSetSlotDouble(vm, 0, host.library.add(std::move(*data)));
}

void shader_set(WrenVM* vm) {
    double id = 0;
    std::string name;
    if (!require_number(vm, 1, id) || !require_text(vm, 2, name)) return;
    assets::ShaderData* shader = vm_of(vm).host().library.shader(static_cast<assets::ShaderId>(id));
    if (!shader) return fail(vm, "no such shader");
    assets::UniformValue value;
    if (wrenGetSlotType(vm, 3) == WREN_TYPE_NUM) {
        value.values[0] = static_cast<float>(wrenGetSlotDouble(vm, 3));
    } else {
        int lanes = 0;
        f32x4 v;
        if (!read_vec(vm, 3, lanes, v)) return fail(vm, "shader values are numbers or vectors");
        for (int i = 0; i < lanes; ++i) value.values[static_cast<std::size_t>(i)] = v[i];
        value.size = static_cast<unsigned>(lanes);
    }
    shader->set(name, value);
}

void model_tuft(WrenVM* vm) {
    double blades = 0, area = 0, width = 0, height = 0, seed = 0;
    Vec4 base, tip;
    if (!require_number(vm, 1, blades) || !require_number(vm, 2, area) || !require_number(vm, 3, width) || !require_number(vm, 4, height) || !require_number(vm, 5, seed) ||
        !require_color(vm, 6, base) || !require_color(vm, 7, tip)) return;
    deliver_mesh(vm, assets::build_tuft(static_cast<unsigned>(blades), static_cast<float>(area), static_cast<float>(width), static_cast<float>(height), static_cast<std::uint64_t>(seed), base, tip));
}

void model_grass(WrenVM* vm) {
    double count = 0, area = 0, height = 0, seed = 0;
    Vec4 base, tip;
    if (!require_number(vm, 1, count) || !require_number(vm, 2, area) || !require_number(vm, 3, height) || !require_number(vm, 4, seed) || !require_color(vm, 5, base) ||
        !require_color(vm, 6, tip)) return;
    auto tuft = assets::build_tuft(18, 0.55f, 0.1f, 1.0f, static_cast<std::uint64_t>(seed), base, tip);
    if (!tuft) return fail(vm, tuft.error());
    assets::Impostor blade_texture = assets::bake_impostor(*tuft, 64, assets::BakeLight{});
    const float fit = static_cast<float>(height) / blade_texture.height;
    auto mesh = assets::build_clumps(static_cast<unsigned>(count), static_cast<float>(area), blade_texture.width * fit, static_cast<float>(height), static_cast<std::uint64_t>(seed), Vec4{1, 1, 1, 1});
    if (!mesh) return fail(vm, mesh.error());
    Host& host = vm_of(vm).host();
    const auto mesh_id = host.library.add(std::move(*mesh));
    const auto texture_id = host.library.add(std::move(blade_texture.texture));
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotDouble(vm, 1, mesh_id);
    wrenInsertInList(vm, 0, -1, 1);
    wrenSetSlotDouble(vm, 1, texture_id);
    wrenInsertInList(vm, 0, -1, 1);
}

void model_rock(WrenVM* vm) {
    double rings = 0, segments = 0, radius = 0, roughness = 0, seed = 0;
    Vec4 color;
    if (!require_number(vm, 1, rings) || !require_number(vm, 2, segments) || !require_number(vm, 3, radius) || !require_number(vm, 4, roughness) ||
        !require_number(vm, 5, seed) || !require_color(vm, 6, color)) return;
    deliver_mesh(vm, assets::build_rock(static_cast<unsigned>(rings), static_cast<unsigned>(segments), static_cast<float>(radius), static_cast<float>(roughness),
                                        static_cast<std::uint64_t>(seed), color));
}

void wind_create(WrenVM* vm) {
    std::vector<double> v;
    if (!read_numbers(vm, 1, v)) return;
    if (v.size() != 13) return fail(vm, "wind needs 13 values");
    world::Wind wind;
    world::WindSettings& s = wind.settings;
    s.seed = static_cast<std::uint64_t>(static_cast<std::int64_t>(v[0]));
    s.direction = Vec3{static_cast<float>(v[1]), 0.0f, static_cast<float>(v[2])};
    s.speed = static_cast<float>(v[3]);
    s.gust = static_cast<float>(v[4]);
    s.gust_scale = static_cast<float>(v[5]);
    s.gust_rate = static_cast<float>(v[6]);
    s.vortex_cell = std::max(1.0f, static_cast<float>(v[7]));
    s.vortex_density = static_cast<float>(v[8]);
    s.vortex_radius_min = static_cast<float>(v[9]);
    s.vortex_radius_max = static_cast<float>(v[10]);
    s.vortex_strength = static_cast<float>(v[11]);
    s.vortex_height = static_cast<float>(v[12]);
    auto& all = vm_of(vm).host().winds;
    all.push_back(wind);
    wrenSetSlotDouble(vm, 0, static_cast<double>(all.size() - 1));
}

const world::Wind* wind_at_index(WrenVM* vm, double id) {
    const auto& all = vm_of(vm).host().winds;
    return id >= 0 && id < static_cast<double>(all.size()) ? &all[static_cast<std::size_t>(id)] : nullptr;
}

void wind_at(WrenVM* vm) {
    double id = 0, time = 0;
    Vec3 position;
    if (!require_number(vm, 1, id) || !require_vec(vm, 2, 3, position) || !require_number(vm, 3, time)) return;
    const world::Wind* wind = wind_at_index(vm, id);
    if (!wind) return fail(vm, "no such wind");
    make_vec(vm, 0, 4, 3, wind->at(position, time).lanes);
}

void particles_emit(WrenVM* vm) {
    std::vector<double> v;
    double wind_id = 0, time = 0, texture = 0, shader = 0;
    if (!read_numbers(vm, 1, v) || !require_number(vm, 2, wind_id) || !require_number(vm, 3, time) || !require_number(vm, 4, texture) || !require_number(vm, 5, shader)) return;
    if (v.size() != 29) return fail(vm, "particles need 29 values");
    world::EmitterSettings s;
    std::size_t i = 0;
    const auto next = [&] { return static_cast<float>(v[i++]); };
    const auto vec3 = [&] { const float x = next(), y = next(), z = next(); return Vec3{x, y, z}; };
    s.count = static_cast<unsigned>(std::min(next(), 2000.0f));
    s.seed = static_cast<std::uint64_t>(next());
    s.box = vec3();
    s.velocity = vec3();
    s.spread = vec3();
    { const float r = next(), g = next(), b = next(), a = next(); s.color = Vec4{r, g, b, a}; }
    s.size = next();
    s.size_spread = next();
    s.stretch = next();
    s.sway = next();
    s.sway_rate = next();
    s.spin = next();
    s.tumble = next();
    s.grounded = next() != 0.0f;
    s.ahead = next();
    s.per_vortex = static_cast<unsigned>(next());
    s.rise = next();
    s.twist = next();
    s.spin_rate = next();
    s.range = next();
    s.texture = static_cast<assets::TextureId>(texture);
    s.shader = static_cast<assets::ShaderId>(shader);
    Host& host = vm_of(vm).host();
    world::emit_particles(s, wind_at_index(vm, wind_id), host.scene.camera, time, host.scene);
}

void scatter_create(WrenVM* vm) {
    double seed = 0;
    if (!require_number(vm, 1, seed)) return;
    auto& all = vm_of(vm).host().scatters;
    all.push_back(std::make_unique<world::Scatter>());
    all.back()->ground = &vm_of(vm).host().terrain;
    all.back()->settings.seed = static_cast<std::uint64_t>(static_cast<std::int64_t>(seed));
    wrenSetSlotDouble(vm, 0, static_cast<double>(all.size() - 1));
}

void scatter_configure(WrenVM* vm) {
    world::Scatter* scatter = scatter_at(vm, 1);
    if (!scatter) return;
    std::vector<double> v;
    if (!read_numbers(vm, 2, v) || v.size() != 22) return fail(vm, "scatter configure needs 22 values");
    if (v[0] <= 0 || v[2] < 1 || v[2] > 16) return fail(vm, "scatter needs cell > 0 and 1..16 per cell");
    scatter->invalidate();
    world::ScatterSettings& s = scatter->settings;
    s.cell = static_cast<float>(v[0]);
    s.density = static_cast<float>(v[1]);
    s.per_cell = static_cast<unsigned>(v[2]);
    s.layer = static_cast<unsigned>(static_cast<std::int64_t>(v[3]));
    s.bands = static_cast<unsigned>(v[4]);
    s.tightness = static_cast<float>(v[5]);
    s.altitude_low = static_cast<float>(v[6]);
    s.altitude_high = static_cast<float>(v[7]);
    s.lod_near = static_cast<float>(v[8]);
    s.lod_far = static_cast<float>(v[9]);
    s.impostor = v[10] != 0.0;
    s.jitter = static_cast<float>(v[11]);
    s.spacing = static_cast<float>(v[12]);
    s.band = static_cast<float>(v[13]);
    s.tilt = static_cast<float>(v[14]);
    s.trunk = static_cast<float>(v[15]);
    s.core = static_cast<float>(v[16]);
    s.core_density = static_cast<float>(v[17]);
    s.flat_band = static_cast<float>(v[18]);
    s.flat_cosine = static_cast<float>(v[19]);
    s.shadow = static_cast<float>(v[20]);
    s.shadow_range = static_cast<float>(v[21]);
}

constexpr int kImpostorSize = 128;

struct ImpostorJob {
    assets::MeshData mesh;
    assets::BakeLight light;
};

void apply_impostor(Host& host, world::Scatter& scatter, unsigned index, unsigned row, assets::Impostor& sheet) {
    assets::TextureData* atlas = host.library.texture(scatter.atlas);
    if (!atlas) return;
    const std::size_t row_bytes = sheet.texture.bytes.size() / world::kImpostorCell;
    for (int y = 0; y < world::kImpostorCell; ++y) {
        std::copy_n(sheet.texture.bytes.data() + static_cast<std::size_t>(y) * row_bytes, row_bytes,
                    atlas->bytes.data() + (static_cast<std::size_t>(row) * world::kImpostorCell + static_cast<std::size_t>(y)) * row_bytes);
    }
    world::Kind kind = scatter.kind(index);
    kind.row = row;
    kind.silhouette = std::move(sheet.silhouette);
    kind.billboard_height = sheet.height;
    kind.billboard_aspect = sheet.width / sheet.height;
    world::build_impostor_templates(kind);
    scatter.update_kind(index, std::move(kind));
}

void scatter_add_with(WrenVM* vm, bool deferred) {
    world::Scatter* scatter = scatter_at(vm, 1);
    double v[7];
    for (int i = 0; scatter && i < 7; ++i) {
        if (!require_number(vm, i + 2, v[i])) return;
    }
    if (!scatter) return;
    Host& host = vm_of(vm).host();
    const assets::MeshData* mesh = host.library.mesh(static_cast<assets::MeshId>(v[0]));
    if (!mesh) return fail(vm, "scatter.add needs a loaded model (wait for Load.then)");
    world::Kind kind;
    kind.mesh = static_cast<assets::MeshId>(v[0]);
    kind.texture = host.library.texture(static_cast<assets::TextureId>(v[1])) ? static_cast<assets::TextureId>(v[1]) : 0;
    kind.weight = static_cast<float>(v[2]);
    kind.min_scale = static_cast<float>(v[3]);
    kind.max_scale = static_cast<float>(v[4]);
    kind.shape = world::fit_shape(*mesh, scatter->settings.bands, scatter->settings.tightness, scatter->settings.trunk > 0.0f ? scatter->settings.trunk : 1.0f);
    kind.shader = static_cast<assets::ShaderId>(v[5]);
    {
        float top = 0.0f;
        for (const assets::Vertex& vertex : mesh->vertices) top = std::max(top, vertex.position[1]);
        float canopy = 0.0f, trunk = 0.0f;
        for (const assets::Vertex& vertex : mesh->vertices) {
            const float radius = __builtin_sqrtf(vertex.position[0] * vertex.position[0] + vertex.position[2] * vertex.position[2]);
            if (vertex.position[1] > top * 0.4f) canopy = std::max(canopy, radius);
            if (vertex.position[1] < top * 0.15f) trunk = std::max(trunk, radius);
        }
        kind.shadow_height = top;
        kind.shadow_canopy = canopy * 0.85f;
        kind.shadow_trunk = std::clamp(trunk * 0.9f, 0.04f, std::max(0.04f, kind.shadow_canopy * 0.25f));
    }
    const unsigned index = scatter->add_kind(kind);
    wrenSetSlotDouble(vm, 0, index);
    if (v[6] == 0.0 || !scatter->settings.impostor || scatter->atlas_rows >= world::kImpostorRows) return;

    const render::Light& light = host.scene.light;
    const assets::BakeLight bake_light{-math::normalized(light.direction), light.color, light.ambient, light.ground, true};
    scatter->baked_light = light;
    scatter->baked = true;
    if (!scatter->atlas) {
        assets::TextureData atlas = assets::make_texture(world::kImpostorCell * world::kImpostorViews, world::kImpostorCell * static_cast<int>(world::kImpostorRows), assets::PixelFormat::Rgb565);
        atlas.smooth = true;
        for (std::size_t i = 0; i + 1 < atlas.bytes.size(); i += 2) {
            const std::uint16_t fill = assets::pack_rgb565(70, 110, 60);
            atlas.bytes[i] = static_cast<std::uint8_t>(fill & 0xFF);
            atlas.bytes[i + 1] = static_cast<std::uint8_t>(fill >> 8);
        }
        scatter->atlas = host.library.add(std::move(atlas));
    }
    const unsigned row = scatter->atlas_rows++;
    auto job = std::make_shared<ImpostorJob>(ImpostorJob{*mesh, bake_light});
    Host* owner = &host;
    auto work = [job, owner, scatter, index, row]() -> Loader::Commit {
        auto sheet = std::make_shared<assets::Impostor>(assets::bake_views(job->mesh, world::kImpostorCell, world::kImpostorViews, job->light));
        return [sheet, owner, scatter, index, row] { apply_impostor(*owner, *scatter, index, row, *sheet); };
    };
    if (deferred) {
        host.loader->submit(std::move(work));
    } else {
        work()();
    }
}

void scatter_add(WrenVM* vm) { scatter_add_with(vm, false); }

void scatter_add_later(WrenVM* vm) { scatter_add_with(vm, true); }

void scatter_clearing(WrenVM* vm) {
    world::Scatter* scatter = scatter_at(vm, 1);
    Vec3 center;
    double radius = 0;
    if (scatter && require_vec(vm, 2, 3, center) && require_number(vm, 3, radius)) scatter->add_clearing({center, static_cast<float>(radius)});
}

void scatter_draw(WrenVM* vm) {
    world::Scatter* scatter = scatter_at(vm, 1);
    double range = 0, cone = 0, inner = 0;
    if (!scatter || !require_number(vm, 2, range) || !require_number(vm, 3, cone) || !require_number(vm, 4, inner)) return;
    Host& host = vm_of(vm).host();
    scatter->draw(static_cast<float>(range), static_cast<float>(cone), static_cast<float>(inner), host.scene);
}

void scatter_hit(WrenVM* vm) {
    world::Scatter* scatter = scatter_at(vm, 1);
    Vec3 center;
    double radius = 0;
    if (!scatter || !require_vec(vm, 2, 3, center) || !require_number(vm, 3, radius)) return;
    const auto hit = scatter->hit(center, static_cast<float>(radius));
    if (!hit) return wrenSetSlotNull(vm, 0);
    const float values[8] = {hit->push.x(), hit->push.y(), hit->push.z(), hit->depth, hit->instance.position.x(), hit->instance.position.y(), hit->instance.position.z(), static_cast<float>(hit->instance.kind)};
    wrenEnsureSlots(vm, 5);
    wrenSetSlotNewList(vm, 0);
    for (float value : values) {
        wrenSetSlotDouble(vm, 4, static_cast<double>(value));
        wrenInsertInList(vm, 0, -1, 4);
    }
}

void draw_model(WrenVM* vm) {
    double mesh = 0, texture = 0, shader = 0;
    Vec3 position, rotation, scale;
    Vec4 tint;
    if (!require_number(vm, 1, mesh) || !require_number(vm, 2, texture) || !require_vec(vm, 3, 3, position) || !require_vec(vm, 4, 3, rotation) ||
        !require_vec(vm, 5, 3, scale) || !require_color(vm, 6, tint) || !require_number(vm, 7, shader)) return;
    render::DrawCommand command;
    command.shader = static_cast<assets::ShaderId>(shader);
    command.mesh = static_cast<assets::MeshId>(mesh);
    command.texture = vm_of(vm).host().library.texture(static_cast<assets::TextureId>(texture)) ? static_cast<assets::TextureId>(texture) : 0;
    command.model = math::Mat4::translation(position) * math::Mat4::rotation_y(rotation.y()) * math::Mat4::rotation_x(rotation.x()) *
                    math::Mat4::rotation_z(rotation.z()) * math::Mat4::scaling(scale);
    command.tint = tint;
    vm_of(vm).host().scene.commands.push_back(command);
}

void draw_clear(WrenVM* vm) {
    Vec4 color;
    if (require_color(vm, 1, color)) vm_of(vm).host().scene.clear = color;
}

void draw_light(WrenVM* vm) {
    Vec3 direction, color, ambient;
    if (!require_vec(vm, 1, 3, direction) || !require_vec(vm, 2, 3, color) || !require_vec(vm, 3, 3, ambient)) return;
    vm_of(vm).host().scene.light = {math::normalized(direction), color, ambient, ambient};
}

void draw_shadow_model(WrenVM* vm) {
    double mesh_id = 0, strength = 0;
    Vec3 position, rotation, scale;
    if (!require_number(vm, 1, mesh_id) || !require_vec(vm, 2, 3, position) || !require_vec(vm, 3, 3, rotation) || !require_vec(vm, 4, 3, scale) || !require_number(vm, 5, strength)) return;
    Host& host = vm_of(vm).host();
    const assets::MeshData* mesh = host.library.mesh(static_cast<assets::MeshId>(mesh_id));
    if (!mesh) return;
    world::ShadowBatch batch{&host.terrain, host.scene.light, host.scene.camera.eye};
    const math::Mat4 model = math::Mat4::translation(position) * math::Mat4::rotation_y(rotation.y()) * math::Mat4::rotation_x(rotation.x()) * math::Mat4::rotation_z(rotation.z()) * math::Mat4::scaling(scale);
    const float height = std::max(position.y() - batch.project(position).y(), 0.0f);
    batch.silhouette(*mesh, model, static_cast<float>(strength) * batch.strength() * std::clamp(1.0f - height / 40.0f, 0.3f, 1.0f));
    batch.flush(host.scene);
}

void draw_bounce(WrenVM* vm) {
    Vec3 color;
    if (require_vec(vm, 1, 3, color)) vm_of(vm).host().scene.light.ground = color;
}

void draw_shadow(WrenVM* vm) {
    Vec3 position;
    double radius = 0, strength = 0;
    if (!require_vec(vm, 1, 3, position) || !require_number(vm, 2, radius) || !require_number(vm, 3, strength)) return;
    Host& host = vm_of(vm).host();
    world::ShadowBatch batch{&host.terrain, host.scene.light, host.scene.camera.eye};
    const Vec3 ground = batch.project(position);
    const float height = std::max(position.y() - ground.y(), 0.0f);
    const float fade = std::clamp(1.0f - height / 40.0f, 0.3f, 1.0f);
    batch.blob(ground, static_cast<float>(radius) * (1.0f + height * 0.03f), static_cast<float>(strength) * batch.strength() * fade);
    batch.flush(host.scene);
}

void draw_fog(WrenVM* vm) {
    Vec3 color;
    double start = 0, end = 0;
    if (!require_vec(vm, 1, 3, color) || !require_number(vm, 2, start) || !require_number(vm, 3, end)) return;
    vm_of(vm).host().scene.fog = {color, static_cast<float>(start), static_cast<float>(end)};
}

void draw_camera(WrenVM* vm) {
    Vec3 eye, target;
    double fov = 0;
    if (!require_vec(vm, 1, 3, eye) || !require_vec(vm, 2, 3, target) || !require_number(vm, 3, fov)) return;
    auto& camera = vm_of(vm).host().scene.camera;
    camera.eye = eye;
    camera.target = target;
    camera.fov_y = static_cast<float>(fov) * (math::kPi / 180.0f);
}

const std::map<std::string, WrenForeignMethodFn, std::less<>>& table() {
    static const std::map<std::string, WrenForeignMethodFn, std::less<>> entries = [] {
        std::map<std::string, WrenForeignMethodFn, std::less<>> m;
        const auto add = [&](bool is_static, std::string_view cls, std::string_view signature, WrenForeignMethodFn fn) {
            m.emplace(std::string{is_static ? "s:" : "i:"} + std::string{cls} + "." + std::string{signature}, fn);
        };
        for (std::string_view cls : {"Vec2", "Vec3", "Vec4"}) {
            add(false, cls, "x", vec_get<0>);
            add(false, cls, "y", vec_get<1>);
            add(false, cls, "z", vec_get<2>);
            add(false, cls, "w", vec_get<3>);
            add(false, cls, "x=(_)", vec_set<0>);
            add(false, cls, "y=(_)", vec_set<1>);
            add(false, cls, "z=(_)", vec_set<2>);
            add(false, cls, "w=(_)", vec_set<3>);
            add(false, cls, "+(_)", vec_add);
            add(false, cls, "-(_)", vec_sub);
            add(false, cls, "*(_)", vec_mul);
            add(false, cls, "/(_)", vec_div);
            add(false, cls, "-", vec_neg);
            add(false, cls, "dot(_)", vec_dot);
            add(false, cls, "cross(_)", vec_cross);
            add(false, cls, "length", vec_length);
            add(false, cls, "lengthSquared", vec_length_squared);
            add(false, cls, "normalized", vec_normalized);
            add(false, cls, "lerp(_,_)", vec_lerp);
            add(false, cls, "toString", vec_to_string);
        }
        add(true, "Math", "sin(_)", math_sin);
        add(true, "Math", "cos(_)", math_cos);
        add(true, "Engine", "log(_)", engine_log);
        add(true, "Random", "seed(_)", random_seed);
        add(true, "Random", "unit", random_unit);
        add(true, "Random", "range(_,_)", random_range);
        add(true, "Random", "integer(_,_)", random_integer);
        add(true, "Random", "hash(_,_)", random_hash);
        add(true, "Random", "state", random_state);
        add(true, "Random", "state=(_)", random_set_state);
        add(true, "Input", "held(_,_)", input_held);
        add(true, "Input", "pressed(_,_)", input_pressed);
        add(true, "Input", "released(_,_)", input_released);
        add(true, "Input", "axis(_,_)", input_axis);
        add(true, "Multiplayer", "playerId", multiplayer_player_id);
        add(true, "Multiplayer", "playerCount", multiplayer_player_count);
        add(true, "Multiplayer", "isHost", multiplayer_is_host);
        add(true, "Multiplayer", "state_", multiplayer_state);
        add(true, "Multiplayer", "listing_", multiplayer_listing);
        add(true, "Multiplayer", "roomCount_", multiplayer_room_count);
        add(true, "Multiplayer", "room_(_)", multiplayer_room);
        add(true, "Multiplayer", "refresh()", multiplayer_refresh);
        add(true, "Multiplayer", "createRoom(_,_)", multiplayer_create_room);
        add(true, "Multiplayer", "joinRoom(_)", multiplayer_join_room);
        add(true, "Multiplayer", "leave()", multiplayer_leave);
        add(true, "Model", "cube_(_,_)", model_cube);
        add(true, "Model", "grid_(_,_,_,_,_,_,_,_)", model_grid);
        add(true, "Model", "sphere_(_,_,_,_)", model_sphere);
        add(true, "Model", "mesh_(_,_,_)", model_mesh);
        add(true, "Model", "load_(_,_,_,_)", model_load);
        add(true, "Model", "paint_(_,_,_)", model_paint);
        add(true, "Model", "facet_(_)", model_facet);
        add(true, "Model", "shade_(_,_)", model_shade);
        add(true, "Texture", "checker_(_,_,_,_,_)", texture_checker);
        add(true, "Texture", "noise_(_,_,_,_,_)", texture_noise);
        add(true, "Texture", "load_(_,_)", texture_load);
        add(true, "Load", "model_(_,_,_,_)", load_model);
        add(true, "Load", "texture_(_,_)", load_texture);
        add(true, "Load", "shader_(_)", load_shader);
        add(true, "Load", "state_(_,_)", load_state);
        add(true, "Load", "total_()", load_total);
        add(true, "Load", "done_()", load_done);
        add(true, "Load", "workers_()", load_workers);
        add(true, "Load", "finish_()", load_finish);
        add(true, "Scatter", "addLater_(_,_,_,_,_,_,_,_)", scatter_add_later);
        add(true, "Scatter", "create_(_)", scatter_create);
        add(true, "Scatter", "configure_(_,_)", scatter_configure);
        add(true, "Scatter", "add_(_,_,_,_,_,_,_,_)", scatter_add);
        add(true, "Scatter", "clearing_(_,_,_)", scatter_clearing);
        add(true, "Scatter", "draw_(_,_,_,_)", scatter_draw);
        add(true, "Scatter", "hit_(_,_,_)", scatter_hit);
        add(true, "Draw", "model_(_,_,_,_,_,_,_)", draw_model);
        add(true, "Draw", "hud_()", draw_hud);
        add(true, "Draw", "vignette_(_)", draw_vignette);
        add(true, "Draw", "bar_(_)", draw_bar);
        add(true, "Terrain", "set_(_,_,_,_)", terrain_set);
        add(true, "Terrain", "height_(_,_)", terrain_height);
        add(true, "Draw", "time_(_)", draw_time);
        add(true, "Draw", "wind_(_)", draw_wind);
        add(true, "Shader", "load_(_)", shader_load);
        add(true, "Shader", "set_(_,_,_)", shader_set);
        add(true, "Model", "tuft_(_,_,_,_,_,_,_)", model_tuft);
        add(true, "Model", "rock_(_,_,_,_,_,_)", model_rock);
        add(true, "Model", "voxels_(_,_,_,_,_,_,_)", model_voxels);
        add(true, "Model", "release_(_)", model_release);
        add(true, "Model", "grass_(_,_,_,_,_,_)", model_grass);
        add(true, "Wind", "create_(_)", wind_create);
        add(true, "Wind", "at_(_,_,_)", wind_at);
        add(true, "Particles", "emit_(_,_,_,_,_)", particles_emit);
        add(true, "Draw", "clear_(_)", draw_clear);
        add(true, "Draw", "light_(_,_,_)", draw_light);
        add(true, "Draw", "bounce_(_)", draw_bounce);
        add(true, "Draw", "shadowModel_(_,_,_,_,_)", draw_shadow_model);
        add(true, "Draw", "shadow_(_,_,_)", draw_shadow);
        add(true, "Draw", "fog_(_,_,_)", draw_fog);
        add(true, "Draw", "camera_(_,_,_)", draw_camera);
        return m;
    }();
    return entries;
}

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

WrenForeignMethodFn bind_method(WrenVM*, const char*, const char* class_name, bool is_static, const char* signature) {
    const std::string key = std::string{is_static ? "s:" : "i:"} + class_name + "." + signature;
    const auto found = table().find(key);
    return found == table().end() ? nullptr : found->second;
}

WrenForeignClassMethods bind_class(WrenVM*, const char*, const char* class_name) {
    WrenForeignClassMethods methods{};
    if (std::strncmp(class_name, "Vec", 3) == 0 && class_name[3] >= '2' && class_name[3] <= '4' && class_name[4] == '\0') {
        methods.allocate = vec_allocate;
    }
    return methods;
}

}
