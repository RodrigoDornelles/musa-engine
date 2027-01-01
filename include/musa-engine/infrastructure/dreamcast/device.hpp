#pragma once

#include <unordered_map>

#include "musa-engine/backend/assets/strip.hpp"
#include "musa-engine/backend/graphics/device.hpp"
#include "musa-engine/infrastructure/dreamcast/shaders.hpp"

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
        float clip_x;
        float clip_y;
        float w;
        float u;
        float v;
        float x;
        float y;
        float depth;
        std::uint32_t argb;
        std::uint32_t oargb;
    };

    struct Texture {
        void* data = nullptr;
        int width = 0;
        int height = 0;
        std::uint32_t format = 0;
        std::size_t updates = 0;
        std::vector<std::uint8_t> shown;
        std::uint32_t revision = 0;
        bool smooth = false;
        bool clamp = false;
    };

    struct Shaded {
        assets::MeshId mesh = 0;
        std::uint32_t revision = 0;
        Material material{};
        std::vector<std::uint32_t> colors;
    };

    struct Stripped {
        std::uint32_t revision = 0;
        assets::Strips strips;
    };

    const std::uint32_t* shaded(const Scene& scene, const assets::MeshData& mesh, const DrawCommand& command, std::uint32_t revision);
    const assets::Strips& strips_for(const assets::MeshData& mesh, const DrawCommand& command, std::uint32_t revision);
    const Texture& texture_for(assets::TextureId id, const assets::Library& library);
    bool upload(Texture& texture, const assets::TextureData& data);
    void release_textures();
    void draw(const Scene& scene, const assets::Library& library, const DrawCommand& command, const math::Mat4& view_projection, int list);
    void build_points(const Scene& scene, const assets::MeshData& mesh, const DrawCommand& command, const math::Mat4& view_projection, std::uint32_t revision);
    void project(Point& point, float near_plane) const;
    void emit(const Point& point, std::uint32_t flags);
    void send_header();
    void triangle(const Point& a, const Point& b, const Point& c, float near_plane);
    bool whole(const Point& a, const Point& b, const Point& c, float near_plane) const;
    bool outside(const Point& a, const Point& b, const Point& c) const;
    void strip(const std::uint16_t* order, std::size_t count, const std::uint16_t* corners, float near_plane);
    void run(const std::uint16_t* order, std::size_t count, const std::uint16_t* corners, float near_plane);

    std::vector<Point> points_;
    std::vector<Shaded> shaded_;
    std::size_t lit_draws_ = 0;
    std::unordered_map<assets::TextureId, Texture> textures_;
    std::unordered_map<assets::MeshId, Stripped> strips_;
    assets::Strips transient_strips_;
    Texture white_;
    std::uint64_t library_uid_ = 0;
    std::size_t submitted_ = 0;
    const void* header_ = nullptr;
    std::uint32_t direct_ = 0;
    float half_width_ = 0.0f;
    float half_height_ = 0.0f;
    bool header_sent_ = false;
    bool full_ = false;
    std::vector<std::string> errors_;
    Stats stats_;
};

}
