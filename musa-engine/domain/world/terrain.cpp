#include "musa-engine/domain/world/terrain.hpp"

#include <cmath>

#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::world {

render::TerrainState Terrain::state() const {
    const auto phase = [this](std::uint64_t n) { return math::Random::to_unit(math::Random::hash64(seed, n)) * math::kTau; };
    return {amplitude, math::kTau / wavelength, phase(1), phase(2), phase(3)};
}

float Terrain::height(float x, float z) const {
    if (step <= 0.0f) return exact(x, z);
    const float cx = std::floor(x / step), cz = std::floor(z / step);
    const float fx = x / step - cx, fz = z / step - cz;
    const auto ix = static_cast<std::int64_t>(cx), iz = static_cast<std::int64_t>(cz);
    const float a = corner(ix, iz), b = corner(ix + 1, iz), c = corner(ix, iz + 1), e = corner(ix + 1, iz + 1);
    return (a * (1.0f - fx) + b * fx) * (1.0f - fz) + (c * (1.0f - fx) + e * fx) * fz;
}

float Terrain::corner(std::int64_t ix, std::int64_t iz) const {
    constexpr std::size_t kSize = 4096;
    if (corners.empty() || cached_seed != seed || cached_wavelength != wavelength || cached_amplitude != amplitude) {
        corners.assign(kSize, Corner{});
        cached_amplitude = amplitude;
        cached = state();
        cached_seed = seed;
        cached_wavelength = wavelength;
    }
    Corner& slot = corners[static_cast<std::size_t>((static_cast<std::uint64_t>(ix) * 73856093u) ^ (static_cast<std::uint64_t>(iz) * 19349663u)) & (kSize - 1)];
    if (!slot.valid || slot.x != ix || slot.z != iz) slot = Corner{ix, iz, exact(static_cast<float>(ix) * step, static_cast<float>(iz) * step), true};
    return slot.value;
}

float Terrain::exact(float x, float z) const {
    if (amplitude == 0.0f) return 0.0f;
    if (cached_seed != seed || cached_wavelength != wavelength) {
        cached = state();
        cached_seed = seed;
        cached_wavelength = wavelength;
    }
    const render::TerrainState& s = cached;
    const float k = s.frequency;
    return s.amplitude * (0.6f * math::sin(x * k + s.phase_a) * math::sin(z * k * 0.8f + s.phase_b) + 0.4f * math::sin((x + z) * k * 0.45f + s.phase_c));
}

}
