#include "common.hpp"

namespace musa::script {

namespace {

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

void wind_at(WrenVM* vm) {
    double id = 0, time = 0;
    Vec3 position;
    if (!require_number(vm, 1, id) || !require_vec(vm, 2, 3, position) || !require_number(vm, 3, time)) return;
    const world::Wind* wind = wind_at_index(vm, id);
    if (!wind) return fail(vm, "no such wind");
    make_vec(vm, 0, 4, 3, wind->at(position, time).lanes);
}


}

void register_wind(Table& table) {
        table.add(true, "Wind", "create_(_)", wind_create);
        table.add(true, "Wind", "at_(_,_,_)", wind_at);
}

}
