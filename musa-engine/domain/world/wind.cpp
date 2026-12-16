#include "musa-engine/domain/world/wind.hpp"

#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::world {

using math::Random;
using math::Vec3;

bool Wind::vortex_in(std::int64_t cell_x, std::int64_t cell_z, Vortex& out) const {
    const std::uint64_t h = Random::hash64(Random::hash64(settings.seed ^ 0x57ed, static_cast<std::uint64_t>(cell_x)), static_cast<std::uint64_t>(cell_z));
    const auto draw = [h](std::uint64_t n) { return Random::to_unit(Random::hash64(h, n)); };
    if (draw(0) >= settings.vortex_density) return false;
    out.center = Vec3{(static_cast<float>(cell_x) + draw(1)) * settings.vortex_cell, 0.0f, (static_cast<float>(cell_z) + draw(2)) * settings.vortex_cell};
    out.radius = settings.vortex_radius_min + (settings.vortex_radius_max - settings.vortex_radius_min) * draw(3);
    out.strength = settings.vortex_strength * (0.6f + 0.8f * draw(4));
    out.spin = draw(5) < 0.5f ? -1.0f : 1.0f;
    out.id = h;
    return true;
}

Vec3 Wind::at(Vec3 p, double time) const {
    const auto t = static_cast<float>(time);
    const Vec3 along = math::normalized(Vec3{settings.direction.x(), 0.0f, settings.direction.z()});
    const Vec3 across{-along.z(), 0.0f, along.x()};
    const float k = settings.gust_scale, rate = settings.gust_rate, g = settings.gust;

    Vec3 wind = along * settings.speed;
    wind = wind + along * (g * (0.6f * math::sin(math::dot(p, along) * k - t * rate) + 0.4f * math::sin(p.z() * k * 1.7f + t * rate * 1.3f)));
    wind = wind + across * (0.5f * g * math::sin(p.x() * k * 1.3f + t * rate * 0.9f));
    wind = wind + Vec3{0.0f, 0.25f * g * math::sin(p.x() * k * 0.8f + p.z() * k + t * rate * 1.1f), 0.0f};

    const float lift = math::clamp(1.0f - p.y() / settings.vortex_height, 0.0f, 1.0f);
    each_vortex(p, settings.vortex_radius_max, [&](const Vortex& v) {
        const float dx = p.x() - v.center.x(), dz = p.z() - v.center.z();
        const float distance = __builtin_sqrtf(dx * dx + dz * dz);
        if (distance >= v.radius || distance < 1e-3f) return;
        const float f = distance / v.radius;
        const float tangent = v.strength * v.spin * 4.0f * f * (1.0f - f);
        const float inward = -v.strength * 0.2f * f * (1.0f - f);
        const float rise = v.strength * 0.6f * (1.0f - f) * (1.0f - f) * lift;
        wind = wind + Vec3{(-dz * tangent + dx * inward) / distance, rise, (dx * tangent + dz * inward) / distance} * lift;
    });
    return wind;
}

}
