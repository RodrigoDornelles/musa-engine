#include "common.hpp"

namespace musa::script {

namespace {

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


}

void register_particles(Table& table) {
        table.add(true, "Particles", "emit_(_,_,_,_,_)", particles_emit);
}

}
