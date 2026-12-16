#include "musa-engine/backend/assets/bake.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "musa-engine/common/math/trig.hpp"

namespace musa::assets {

using math::Vec3;

namespace {

constexpr int kSuper = 2;
constexpr int kDilation = 14;

struct Sample {
    float depth = std::numeric_limits<float>::infinity();
    float rgb[3] = {};
    bool covered = false;
};

struct Pixel {
    float rgb[3] = {};
    bool opaque = false;
    bool filled = false;
};

void rasterize(const Vertex (&v)[3], const float low[3], float cx, float width, float height, int side, const BakeLight& light, std::vector<Sample>& samples) {
    float sx[3], sy[3];
    for (int i = 0; i < 3; ++i) {
        sx[i] = ((cx - v[i].position[0]) / width + 0.5f) * static_cast<float>(side);
        sy[i] = (1.0f - (v[i].position[1] - low[1]) / height) * static_cast<float>(side);
    }
    const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    if (std::fabs(area) < 1e-6f) return;

    float tint[3] = {};
    for (const Vertex& vertex : v) {
        for (int k = 0; k < 3; ++k) tint[k] += static_cast<float>(vertex.color[k]) / (255.0f * 3.0f);
    }
    float shade[3] = {1, 1, 1};
    if (light.lit) {
        const Vec3 a = position_of(v[0]), b = position_of(v[1]), c = position_of(v[2]);
        const Vec3 n = math::normalized(math::cross(b - a, c - a));
        const float diffuse = std::max(math::dot(n, light.toward) + 0.2f, 0.0f) * 0.8333f;
        const float up = n.y() * 0.5f + 0.5f;
        for (int k = 0; k < 3; ++k) shade[k] = std::min(1.0f, light.ground[k] + (light.ambient[k] - light.ground[k]) * up + light.color[k] * diffuse);
    }

    const int x0 = std::max(0, static_cast<int>(std::floor(std::min({sx[0], sx[1], sx[2]}))));
    const int x1 = std::min(side - 1, static_cast<int>(std::ceil(std::max({sx[0], sx[1], sx[2]}))));
    const int y0 = std::max(0, static_cast<int>(std::floor(std::min({sy[0], sy[1], sy[2]}))));
    const int y1 = std::min(side - 1, static_cast<int>(std::ceil(std::max({sy[0], sy[1], sy[2]}))));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area;
            const float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area;
            const float w2 = 1.0f - w0 - w1;
            if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f) continue;
            const float depth = w0 * v[0].position[2] + w1 * v[1].position[2] + w2 * v[2].position[2];
            Sample& sample = samples[static_cast<std::size_t>(y) * static_cast<std::size_t>(side) + static_cast<std::size_t>(x)];
            if (depth >= sample.depth) continue;
            sample.depth = depth;
            sample.covered = true;
            for (int k = 0; k < 3; ++k) sample.rgb[k] = tint[k] * shade[k];
        }
    }
}

std::vector<Pixel> resolve(const std::vector<Sample>& samples, int size) {
    const int side = size * kSuper;
    std::vector<Pixel> pixels(static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            Pixel& pixel = pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)];
            int covered = 0;
            for (int sy = 0; sy < kSuper; ++sy) {
                for (int sx = 0; sx < kSuper; ++sx) {
                    const Sample& sample = samples[static_cast<std::size_t>(y * kSuper + sy) * static_cast<std::size_t>(side) + static_cast<std::size_t>(x * kSuper + sx)];
                    if (!sample.covered) continue;
                    ++covered;
                    for (int k = 0; k < 3; ++k) pixel.rgb[k] += sample.rgb[k];
                }
            }
            pixel.opaque = covered * 2 >= kSuper * kSuper;
            pixel.filled = covered > 0;
            if (covered > 0) {
                for (float& channel : pixel.rgb) channel /= static_cast<float>(covered);
            }
        }
    }
    return pixels;
}

void dilate(std::vector<Pixel>& pixels, int size) {
    for (int pass = 0; pass < size; ++pass) {
        std::vector<Pixel> next = pixels;
        bool changed = false;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                Pixel& pixel = next[static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)];
                if (pixel.filled) continue;
                float sum[3] = {};
                int neighbours = 0;
                for (const int offset : {-1, 1}) {
                    for (int axis = 0; axis < 2; ++axis) {
                        const int nx = x + (axis == 0 ? offset : 0), ny = y + (axis == 1 ? offset : 0);
                        if (nx < 0 || ny < 0 || nx >= size || ny >= size) continue;
                        const Pixel& other = pixels[static_cast<std::size_t>(ny) * static_cast<std::size_t>(size) + static_cast<std::size_t>(nx)];
                        if (!other.filled) continue;
                        for (int k = 0; k < 3; ++k) sum[k] += other.rgb[k];
                        ++neighbours;
                    }
                }
                if (neighbours == 0) continue;
                for (int k = 0; k < 3; ++k) pixel.rgb[k] = sum[k] / static_cast<float>(neighbours);
                pixel.filled = true;
                changed = true;
            }
        }
        pixels = std::move(next);
        if (!changed) break;
    }
}

std::vector<float> extents(const std::vector<Pixel>& pixels, int size) {
    std::vector<float> out(static_cast<std::size_t>(kSilhouetteLevels) * 2, 0.0f);
    const float band = static_cast<float>(size) / static_cast<float>(kSilhouetteLevels - 1) * 0.5f;
    for (int level = 0; level < kSilhouetteLevels; ++level) {
        const float centre = (1.0f - static_cast<float>(level) / static_cast<float>(kSilhouetteLevels - 1)) * static_cast<float>(size);
        const int y0 = std::max(0, static_cast<int>(std::floor(centre - band)));
        const int y1 = std::min(size - 1, static_cast<int>(std::ceil(centre + band)) - 1);
        int low = size, high = -1;
        for (int y = y0; y <= y1; ++y) {
            for (int x = 0; x < size; ++x) {
                if (!pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)].opaque) continue;
                low = std::min(low, x);
                high = std::max(high, x);
            }
        }
        if (high < low) continue;
        out[static_cast<std::size_t>(level) * 2] = std::max(-1.0f, (static_cast<float>(low) - 1.0f) / static_cast<float>(size) * 2.0f - 1.0f);
        out[static_cast<std::size_t>(level) * 2 + 1] = std::min(1.0f, (static_cast<float>(high) + 2.0f) / static_cast<float>(size) * 2.0f - 1.0f);
    }
    return out;
}

unsigned byte_of(float value) { return static_cast<unsigned>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); }

}

Impostor bake_impostor(const MeshData& mesh, int size, const BakeLight& light, float frame_width) {
    Impostor out;
    out.texture = make_texture(size, size, PixelFormat::Rgb565);
    out.texture.smooth = true;
    if (mesh.indices.size() < 3) return out;

    float low[3] = {1e30f, 1e30f, 1e30f}, high[3] = {-1e30f, -1e30f, -1e30f};
    for (const Vertex& vertex : mesh.vertices) {
        for (int axis = 0; axis < 3; ++axis) {
            low[axis] = std::min(low[axis], vertex.position[axis]);
            high[axis] = std::max(high[axis], vertex.position[axis]);
        }
    }
    out.width = frame_width > 0.0f ? frame_width : std::max(high[0] - low[0], 1e-3f);
    out.height = std::max(high[1] - low[1], 1e-3f);
    const float cx = frame_width > 0.0f ? 0.0f : 0.5f * (low[0] + high[0]);

    const int side = size * kSuper;
    std::vector<Sample> samples(static_cast<std::size_t>(side) * static_cast<std::size_t>(side));
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vertex triangle[3] = {mesh.vertices[mesh.indices[i]], mesh.vertices[mesh.indices[i + 1]], mesh.vertices[mesh.indices[i + 2]]};
        rasterize(triangle, low, cx, out.width, out.height, side, light, samples);
    }

    std::vector<Pixel> pixels = resolve(samples, size);
    out.silhouette = extents(pixels, size);
    dilate(pixels, size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const Pixel& pixel = pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x)];
            out.texture.put(x, y, byte_of(pixel.rgb[0]), byte_of(pixel.rgb[1]), byte_of(pixel.rgb[2]), pixel.opaque ? 255 : 0);
        }
    }
    return out;
}

Impostor bake_views(const MeshData& mesh, int size, int views, const BakeLight& light) {
    std::vector<MeshData> rotated(static_cast<std::size_t>(views), mesh);
    float widest = 1e-3f;
    for (int v = 0; v < views; ++v) {
        const float angle = static_cast<float>(v) * math::kTau / static_cast<float>(views);
        const float c = math::cos(angle), s = math::sin(angle);
        float low = 1e30f, high = -1e30f;
        for (Vertex& vertex : rotated[static_cast<std::size_t>(v)].vertices) {
            const float x = vertex.position[0], z = vertex.position[2];
            vertex.position[0] = c * x + s * z;
            vertex.position[2] = -s * x + c * z;
            low = std::min(low, vertex.position[0]);
            high = std::max(high, vertex.position[0]);
        }
        widest = std::max(widest, 2.0f * std::max(std::fabs(low), std::fabs(high)));
    }
    Impostor out;
    out.width = widest;
    out.texture = make_texture(size * views, size, PixelFormat::Rgb565);
    out.texture.smooth = true;
    const std::size_t row_bytes = static_cast<std::size_t>(size) * 2;
    for (int v = 0; v < views; ++v) {
        Impostor view = bake_impostor(rotated[static_cast<std::size_t>(v)], size, light, widest);
        out.height = view.height;
        out.silhouette.insert(out.silhouette.end(), view.silhouette.begin(), view.silhouette.end());
        for (int y = 0; y < size; ++y) {
            std::copy_n(view.texture.bytes.data() + static_cast<std::size_t>(y) * row_bytes, row_bytes,
                        out.texture.bytes.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(views) + static_cast<std::size_t>(v)) * row_bytes);
        }
    }
    return out;
}

MeshData build_billboard_quad(float width, float height) {
    MeshData mesh;
    const math::Vec4 white{1, 1, 1, 1};
    const float half = width * 0.5f;
    mesh.vertices = {make_vertex({-half, 0, 0}, {0, 1, 0}, 0, 1, white), make_vertex({half, 0, 0}, {0, 1, 0}, 1, 1, white), make_vertex({half, height, 0}, {0, 1, 0}, 1, 0, white),
                     make_vertex({-half, height, 0}, {0, 1, 0}, 0, 0, white)};
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}

}
