#include "musa-engine/frontend/dev/splash.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <vector>

namespace musa::game {

namespace {

#include "musa_splash.hpp"

struct SplashRect {
    int x;
    int y;
    int width;
    int height;
};

struct Bitmap {
    int width = 0;
    int height = 0;
    const unsigned char* rows = nullptr;

    bool ink(int x, int y) const { return rows[y * ((width + 7) / 8) + x / 8] & (0x80 >> (x % 8)); }
};

Bitmap parse() {
    const char* at = reinterpret_cast<const char*>(musa_logo);
    const char* end = at + musa_logo_size;
    Bitmap bitmap;
    if (musa_logo_size < 3 || at[0] != 'P' || at[1] != '4') return bitmap;
    at = std::from_chars(at + 3, end, bitmap.width).ptr;
    at = std::from_chars(at + 1, end, bitmap.height).ptr;
    const auto bytes = static_cast<std::size_t>((bitmap.width + 7) / 8) * static_cast<std::size_t>(bitmap.height);
    if (bitmap.width <= 0 || bitmap.height <= 0 || static_cast<std::size_t>(end - at - 1) < bytes) return {};
    bitmap.rows = reinterpret_cast<const unsigned char*>(at + 1);
    return bitmap;
}

std::vector<SplashRect> splash_rects(int screen_width, int screen_height) {
    const Bitmap bitmap = parse();
    std::vector<SplashRect> rects;
    if (!bitmap.rows) return rects;
    const int scale = std::max(1, std::min(screen_width / 2 / bitmap.width, screen_height / 3 / bitmap.height));
    const int left = (screen_width - bitmap.width * scale) / 2;
    const int top = (screen_height - bitmap.height * scale) / 2;
    for (int y = 0; y < bitmap.height; ++y) {
        for (int x = 0; x < bitmap.width;) {
            if (!bitmap.ink(x, y)) {
                ++x;
                continue;
            }
            const int from = x;
            while (x < bitmap.width && bitmap.ink(x, y)) ++x;
            const SplashRect run{left + from * scale, top + y * scale, (x - from) * scale, scale};
            const auto above = std::find_if(rects.begin(), rects.end(), [&](const SplashRect& rect) {
                return rect.x == run.x && rect.width == run.width && rect.y + rect.height == run.y;
            });
            if (above != rects.end()) above->height += scale;
            else rects.push_back(run);
        }
    }
    return rects;
}

}

void hud_rect(graphics::Scene& scene, double x, double y, double width, double height, math::Vec4 color) {
    assets::MeshData mesh = scene.borrow();
    const float left = static_cast<float>(x / scene.width * 2.0 - 1.0), right = static_cast<float>((x + width) / scene.width * 2.0 - 1.0);
    const float top = static_cast<float>(1.0 - y / scene.height * 2.0), bottom = static_cast<float>(1.0 - (y + height) / scene.height * 2.0);
    const float xs[4] = {left, right, right, left}, ys[4] = {top, top, bottom, bottom};
    for (int i = 0; i < 4; ++i) mesh.vertices.push_back(assets::make_vertex({xs[i], ys[i], 0}, {0, 1, 0}, 0, 0, color));
    for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(k);
    scene.transients.push_back(std::move(mesh));
    graphics::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}

void draw_splash(graphics::Scene& scene) {
    for (const SplashRect& rect : splash_rects(scene.width, scene.height)) {
        hud_rect(scene, rect.x, rect.y, rect.width, rect.height, math::Vec4{1.0f, 1.0f, 1.0f, 1.0f});
    }
}

}
