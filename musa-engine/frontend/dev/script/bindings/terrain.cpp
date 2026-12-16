#include "common.hpp"

namespace musa::script {

namespace {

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


}

void register_terrain(Table& table) {
        table.add(true, "Terrain", "set_(_,_,_,_)", terrain_set);
        table.add(true, "Terrain", "height_(_,_)", terrain_height);
}

}
