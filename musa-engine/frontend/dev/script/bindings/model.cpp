#include "common.hpp"

namespace musa::script {

namespace {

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

void build_mesh(WrenVM* vm, int extra) {
    wrenEnsureSlots(vm, 8);
    std::vector<Vec3> normals;
    std::vector<math::Vec2> uvs;
    if (extra > 0) {
        if (wrenGetSlotType(vm, 4) != WREN_TYPE_LIST) return fail(vm, "normals need a list of Vec3");
        const int count = wrenGetListCount(vm, 4);
        if (count == 0) return fail(vm, "one normal per position");
        for (int i = 0; i < count; ++i) {
            wrenGetListElement(vm, 4, i, 6);
            Vec3 n;
            if (!require_vec(vm, 6, 3, n)) return;
            normals.push_back(n);
        }
    }
    if (extra > 1) {
        if (wrenGetSlotType(vm, 5) != WREN_TYPE_LIST) return fail(vm, "uvs need a list of Vec2");
        const int count = wrenGetListCount(vm, 5);
        if (count == 0) return fail(vm, "one uv per position");
        for (int i = 0; i < count; ++i) {
            wrenGetListElement(vm, 5, i, 6);
            math::Vec2 uv;
            if (!require_vec(vm, 6, 2, uv)) return;
            uvs.push_back(uv);
        }
    }
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_LIST || wrenGetSlotType(vm, 2) != WREN_TYPE_LIST) return fail(vm, "mesh needs a list of Vec3 and a list of indices");
    std::vector<Vec4> colors;
    if (wrenGetSlotType(vm, 3) == WREN_TYPE_LIST) {
        const int color_count = wrenGetListCount(vm, 3);
        for (int i = 0; i < color_count; ++i) {
            wrenGetListElement(vm, 3, i, 6);
            Vec4 color;
            if (!require_color(vm, 6, color)) return;
            colors.push_back(color);
        }
    } else {
        Vec4 color;
        if (!require_color(vm, 3, color)) return;
        colors.push_back(color);
    }
    std::vector<Vec3> positions;
    const int vertex_count = wrenGetListCount(vm, 1);
    for (int i = 0; i < vertex_count; ++i) {
        wrenGetListElement(vm, 1, i, 6);
        Vec3 p;
        if (!require_vec(vm, 6, 3, p)) return;
        positions.push_back(p);
    }
    std::vector<std::uint16_t> indices;
    const int index_count = wrenGetListCount(vm, 2);
    for (int i = 0; i < index_count; ++i) {
        wrenGetListElement(vm, 2, i, 6);
        double value = 0;
        if (!require_number(vm, 6, value)) return;
        indices.push_back(static_cast<std::uint16_t>(value));
    }
    if (wrenGetSlotType(vm, 3) == WREN_TYPE_LIST && colors.size() != positions.size()) return fail(vm, "mesh needs one color per position");
    deliver_mesh(vm, assets::build_from_triangles(positions, indices, colors, normals, uvs));
}

void model_mesh(WrenVM* vm) { build_mesh(vm, 0); }
void model_mesh_normals(WrenVM* vm) { build_mesh(vm, 1); }
void model_mesh_uvs(WrenVM* vm) { build_mesh(vm, 2); }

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
    vm_of(vm).host().library.touch(static_cast<assets::MeshId>(id));
    wrenSetSlotDouble(vm, 0, static_cast<double>(painted));
}

void model_facet(WrenVM* vm) {
    double id = 0;
    if (!require_number(vm, 1, id)) return;
    assets::MeshData* mesh = vm_of(vm).host().library.mesh(static_cast<assets::MeshId>(id));
    if (!mesh) return fail(vm, "facet needs a loaded model");
    assets::orient_outward(*mesh);
    if (mesh->indices.size() <= assets::kMaxVertices) *mesh = assets::flatten(*mesh);
    vm_of(vm).host().library.touch(static_cast<assets::MeshId>(id));
    wrenSetSlotDouble(vm, 0, static_cast<double>(mesh->vertices.size()));
}

void model_shade(WrenVM* vm) {
    double id = 0, floor = 0;
    if (!require_number(vm, 1, id) || !require_number(vm, 2, floor)) return;
    assets::MeshData* mesh = vm_of(vm).host().library.mesh(static_cast<assets::MeshId>(id));
    if (!mesh) return fail(vm, "shade needs a loaded model");
    assets::bake_height_shade(*mesh, static_cast<float>(floor));
    vm_of(vm).host().library.touch(static_cast<assets::MeshId>(id));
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


}

void register_model(Table& table) {
        table.add(true, "Model", "cube_(_,_)", model_cube);
        table.add(true, "Model", "grid_(_,_,_,_,_,_,_,_)", model_grid);
        table.add(true, "Model", "sphere_(_,_,_,_)", model_sphere);
        table.add(true, "Model", "mesh_(_,_,_)", model_mesh);
        table.add(true, "Model", "mesh_(_,_,_,_)", model_mesh_normals);
        table.add(true, "Model", "mesh_(_,_,_,_,_)", model_mesh_uvs);
        table.add(true, "Model", "load_(_,_,_,_)", model_load);
        table.add(true, "Model", "paint_(_,_,_)", model_paint);
        table.add(true, "Model", "facet_(_)", model_facet);
        table.add(true, "Model", "shade_(_,_)", model_shade);
        table.add(true, "Model", "tuft_(_,_,_,_,_,_,_)", model_tuft);
        table.add(true, "Model", "rock_(_,_,_,_,_,_)", model_rock);
        table.add(true, "Model", "voxels_(_,_,_,_,_,_,_)", model_voxels);
        table.add(true, "Model", "release_(_)", model_release);
        table.add(true, "Model", "grass_(_,_,_,_,_,_)", model_grass);
}

}
