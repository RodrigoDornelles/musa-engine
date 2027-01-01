#include "musa-engine/domain/world/terrain.hpp"

#include <cmath>

#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::world {

namespace {

constexpr std::uint32_t kSide = 64;

}

graphics::TerrainState Terrain::state() const {
    const auto phase = [this](std::uint64_t n) { return math::Random::to_unit(math::Random::hash64(seed, n)) * math::kTau; };
    return {amplitude, math::kTau / wavelength, phase(1), phase(2), phase(3)};
}

float Terrain::height(float x, float z) const {
    if (step <= 0.0f) return exact(x, z);
    const float cx = std::floor(x / step), cz = std::floor(z / step);
    const float fx = x / step - cx, fz = z / step - cz;
    const auto ix = static_cast<std::int32_t>(cx), iz = static_cast<std::int32_t>(cz);
    refresh();
    const float a = corner(ix, iz), b = corner(ix + 1, iz), c = corner(ix, iz + 1), e = corner(ix + 1, iz + 1);
    return (a * (1.0f - fx) + b * fx) * (1.0f - fz) + (c * (1.0f - fx) + e * fx) * fz;
}

void Terrain::refresh() const {
    if (!corners.empty() && cached_seed == seed && cached_wavelength == wavelength && cached_amplitude == amplitude) return;
    corners.assign(kSide * kSide, Corner{});
    cached_amplitude = amplitude;
    cached = state();
    cached_seed = seed;
    cached_wavelength = wavelength;
}

float Terrain::corner(std::int32_t ix, std::int32_t iz) const {
    Corner& slot = corners[(static_cast<std::uint32_t>(ix) & (kSide - 1)) + (static_cast<std::uint32_t>(iz) & (kSide - 1)) * kSide];
    if (slot.x != ix || slot.z != iz) slot = Corner{ix, iz, exact(static_cast<float>(ix) * step, static_cast<float>(iz) * step)};
    return slot.value;
}

float Terrain::exact(float x, float z) const {
    if (amplitude == 0.0f) return 0.0f;
    if (cached_seed != seed || cached_wavelength != wavelength) {
        cached = state();
        cached_seed = seed;
        cached_wavelength = wavelength;
    }
    const graphics::TerrainState& s = cached;
    const float k = s.frequency;
    return s.amplitude * (0.6f * math::sin(x * k + s.phase_a) * math::sin(z * k * 0.8f + s.phase_b) + 0.4f * math::sin((x + z) * k * 0.45f + s.phase_c));
}

}
