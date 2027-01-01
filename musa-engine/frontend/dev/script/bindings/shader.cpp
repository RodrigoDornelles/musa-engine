#include "common.hpp"

namespace musa::script {

namespace {

void shader_load(WrenVM* vm) {
    std::string relative;
    if (!require_text(vm, 1, relative)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    auto text = read_text(*path);
    if (!text) return fail(vm, text.error());
    auto data = graphics::split_shader(*text);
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


}

void register_shader(Table& table) {
        table.add(true, "Shader", "load_(_)", shader_load);
        table.add(true, "Shader", "set_(_,_,_)", shader_set);
}

}
