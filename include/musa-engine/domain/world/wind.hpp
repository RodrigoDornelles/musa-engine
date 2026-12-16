#pragma once

#include <cstdint>

#include "musa-engine/common/math/vec.hpp"

namespace musa::world {

struct WindSettings {
    std::uint64_t seed = 1;
    math::Vec3 direction{1, 0, 0};
    float speed = 6.0f;
    float gust = 3.0f;
    float gust_scale = 0.02f;
    float gust_rate = 0.6f;
    float vortex_cell = 70.0f;
    float vortex_density = 0.5f;
    float vortex_radius_min = 6.0f;
    float vortex_radius_max = 14.0f;
    float vortex_strength = 10.0f;
    float vortex_height = 14.0f;
};

struct Vortex {
    math::Vec3 center;
    float radius = 0.0f;
    float strength = 0.0f;
    float spin = 1.0f;
    std::uint64_t id = 0;
};

class Wind {
public:
    WindSettings settings;

    math::Vec3 at(math::Vec3 position, double time) const;
    bool vortex_in(std::int64_t cell_x, std::int64_t cell_z, Vortex& out) const;

    template <class Fn>
    void each_vortex(math::Vec3 center, float range, Fn&& fn) const {
        const float cell = settings.vortex_cell;
        const auto lo_x = static_cast<std::int64_t>(__builtin_floorf((center.x() - range) / cell));
        const auto hi_x = static_cast<std::int64_t>(__builtin_floorf((center.x() + range) / cell));
        const auto lo_z = static_cast<std::int64_t>(__builtin_floorf((center.z() - range) / cell));
        const auto hi_z = static_cast<std::int64_t>(__builtin_floorf((center.z() + range) / cell));
        for (std::int64_t cz = lo_z; cz <= hi_z; ++cz) {
            for (std::int64_t cx = lo_x; cx <= hi_x; ++cx) {
                Vortex vortex;
                if (vortex_in(cx, cz, vortex)) fn(vortex);
            }
        }
    }
};

}
