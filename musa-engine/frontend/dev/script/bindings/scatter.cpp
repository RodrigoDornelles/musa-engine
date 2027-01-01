#include "common.hpp"

namespace musa::script {

namespace {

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

    const graphics::Light& light = host.scene.light;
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


}

void register_scatter(Table& table) {
        table.add(true, "Scatter", "addLater_(_,_,_,_,_,_,_,_)", scatter_add_later);
        table.add(true, "Scatter", "create_(_)", scatter_create);
        table.add(true, "Scatter", "configure_(_,_)", scatter_configure);
        table.add(true, "Scatter", "add_(_,_,_,_,_,_,_,_)", scatter_add);
        table.add(true, "Scatter", "clearing_(_,_,_)", scatter_clearing);
        table.add(true, "Scatter", "draw_(_,_,_,_)", scatter_draw);
        table.add(true, "Scatter", "hit_(_,_,_)", scatter_hit);
}

}
