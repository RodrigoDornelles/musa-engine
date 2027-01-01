#pragma once

#include "musa-engine/backend/graphics/device.hpp"

namespace musa::graphics::dreamcast {

class Device final : public graphics::Device {
public:
    Device();
    ~Device() override;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    void render(const Scene& scene, const assets::Library& library, Target target) override;
    std::vector<std::string> take_errors() override;
    const Stats& stats() const override { return stats_; }

private:
    struct Point {
        math::Vec4 clip;
        math::Vec4 color;
    };

    void triangle(const Point& a, const Point& b, const Point& c, const Target& target, float near_plane, bool mirrored);

    std::vector<Point> points_;
    std::vector<std::string> errors_;
    Stats stats_;
};

}
