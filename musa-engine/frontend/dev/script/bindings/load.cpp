#include "common.hpp"

namespace musa::script {

namespace {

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
        if (auto text = read_text(file)) *result = graphics::split_shader(*text);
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

}

void register_load(Table& table) {
        table.add(true, "Load", "model_(_,_,_,_)", load_model);
        table.add(true, "Load", "texture_(_,_)", load_texture);
        table.add(true, "Load", "shader_(_)", load_shader);
        table.add(true, "Load", "state_(_,_)", load_state);
        table.add(true, "Load", "total_()", load_total);
        table.add(true, "Load", "done_()", load_done);
        table.add(true, "Load", "workers_()", load_workers);
        table.add(true, "Load", "finish_()", load_finish);
}

}
