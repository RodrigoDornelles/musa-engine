#include "musa-engine/backend/graphics/text.hpp"

namespace musa::graphics {

namespace {

constexpr std::size_t kMaxVertices = 65532;

assets::MeshData& batch_for(Scene& scene, assets::TextureId texture) {
    if (!scene.commands.empty()) {
        const DrawCommand& last = scene.commands.back();
        if (last.shader == assets::kShaderText && last.texture == texture && last.transient == scene.transients.size() &&
            scene.transients.back().vertices.size() < kMaxVertices) {
            return scene.transients.back();
        }
    }
    scene.transients.push_back(scene.borrow());
    DrawCommand command;
    command.shader = assets::kShaderText;
    command.texture = texture;
    command.blend = true;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    scene.commands.push_back(command);
    return scene.transients.back();
}

}

void append_text(Scene& scene, std::span<const assets::GlyphQuad> quads, const math::Vec4& color) {
    if (scene.width <= 0 || scene.height <= 0) return;
    const float sx = 2.0f / static_cast<float>(scene.width), sy = 2.0f / static_cast<float>(scene.height);
    for (const assets::GlyphQuad& q : quads) {
        assets::MeshData& mesh = batch_for(scene, q.texture);
        const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
        const float x0 = q.x * sx - 1.0f, x1 = (q.x + q.width) * sx - 1.0f;
        const float y0 = 1.0f - q.y * sy, y1 = 1.0f - (q.y + q.height) * sy;
        mesh.vertices.push_back(assets::make_vertex({x0, y0, 0}, {0, 1, 0}, q.u0, q.v0, color));
        mesh.vertices.push_back(assets::make_vertex({x0, y1, 0}, {0, 1, 0}, q.u0, q.v1, color));
        mesh.vertices.push_back(assets::make_vertex({x1, y1, 0}, {0, 1, 0}, q.u1, q.v1, color));
        mesh.vertices.push_back(assets::make_vertex({x1, y0, 0}, {0, 1, 0}, q.u1, q.v0, color));
        for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
    }
}

}
