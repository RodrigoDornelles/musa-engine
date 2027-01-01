#include <cstdio>

#include <kos.h>

#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/backend/assets/mesh.hpp"
#include "musa-engine/backend/graphics/scene.hpp"
#include "musa-engine/infrastructure/dreamcast/device.hpp"

KOS_INIT_FLAGS(INIT_DEFAULT);

namespace {

using namespace musa;

constexpr int kWidth = 640;
constexpr int kHeight = 480;
constexpr unsigned kReportFrames = 120;

assets::MeshData cube() {
    struct Face {
        math::Vec3 normal, right, up;
        math::Vec4 color;
    };
    const Face faces[] = {
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}, {0.90f, 0.20f, 0.20f, 1}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}, {0.20f, 0.80f, 0.30f, 1}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}, {0.20f, 0.40f, 0.90f, 1}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}, {0.90f, 0.80f, 0.20f, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {0.80f, 0.30f, 0.80f, 1}},
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}, {0.20f, 0.80f, 0.80f, 1}},
    };
    constexpr float kCorners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};

    assets::MeshData mesh;
    for (const Face& face : faces) {
        const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
        for (const auto& corner : kCorners) {
            const math::Vec3 position = face.normal + face.right * corner[0] + face.up * corner[1];
            mesh.vertices.push_back(assets::make_vertex(position, face.normal, 0, 0, face.color));
        }
        for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
    }
    return mesh;
}

}

int main() {
    assets::Library library;
    graphics::Scene scene;
    scene.width = kWidth;
    scene.height = kHeight;

    graphics::DrawCommand command;
    command.mesh = library.add(cube());
    scene.commands.push_back(command);

    graphics::dreamcast::Device device;
    float angle = 0.0f;
    for (unsigned frame = 1;; ++frame) {
        angle += 0.02f;
        scene.commands[0].model = math::Mat4::rotation_y(angle) * math::Mat4::rotation_x(angle * 0.7f);
        device.render(scene, library, {0, kWidth, kHeight});
        if (frame % kReportFrames == 0) {
            pvr_stats_t stats;
            pvr_get_stats(&stats);
            std::printf("musa: %u triangles, %.1f fps\n", static_cast<unsigned>(device.stats().triangles), static_cast<double>(stats.frame_rate));
        }
    }
}
