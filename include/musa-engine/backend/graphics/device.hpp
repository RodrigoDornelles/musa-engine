#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "musa-engine/backend/graphics/scene.hpp"

namespace musa::graphics {

struct Target {
    unsigned framebuffer = 0;
    int width = 0;
    int height = 0;
    enum class Filter { Bilinear, Nearest } filter = Filter::Bilinear;
};

struct Stats {
    std::uint64_t triangles = 0;
    std::uint32_t draws = 0;
    std::uint64_t static_vertices = 0;
    std::uint64_t streamed_vertices = 0;
    std::uint64_t streamed_bytes = 0;
};

class Device {
public:
    virtual ~Device() = default;

    virtual void render(const Scene& scene, const assets::Library& library, Target target) = 0;
    virtual std::vector<std::string> take_errors() = 0;
    virtual const Stats& stats() const = 0;
};

}
