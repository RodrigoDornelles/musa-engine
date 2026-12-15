#include "musa-engine/world/terrain.hpp"

#include <cmath>

#include "musa-engine/math/random.hpp"
#include "musa-engine/math/trig.hpp"

namespace musa::world {

render::TerrainState Terrain::state() const {
    const auto phase = [this](std::uint64_t n) { return math::Random::to_unit(math::Random::hash64(seed, n)) * math::kTau; };
    return {amplitude, math::kTau / wavelength, phase(1), phase(2), phase(3)};
}

float Terrain::height(float x, float z) const {
    if (step <= 0.0f) return exact(x, z);
    const float gx = std::floor(x / step) * step, gz = std::floor(z / step) * step;
    const float fx = (x - gx) / step, fz = (z - gz) / step;
    const float a = exact(gx, gz), b = exact(gx + step, gz), c = exact(gx, gz + step), e = exact(gx + step, gz + step);
    return (a * (1.0f - fx) + b * fx) * (1.0f - fz) + (c * (1.0f - fx) + e * fx) * fz;
}

float Terrain::exact(float x, float z) const {
    if (amplitude == 0.0f) return 0.0f;
    const render::TerrainState s = state();
    const float k = s.frequency;
    return s.amplitude * (0.6f * math::sin(x * k + s.phase_a) * math::sin(z * k * 0.8f + s.phase_b) + 0.4f * math::sin((x + z) * k * 0.45f + s.phase_c));
}

}
