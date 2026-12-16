#include "musa-engine/backend/assets/simplify.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include "meshoptimizer.h"

namespace musa::assets {

namespace {

constexpr float kTargetError = 0.2f;
constexpr float kColorWeight = 0.15f;
constexpr std::size_t kColorChannels = 3;

struct WeldKey {
    float position[3];
    std::uint8_t color[4];
    std::int8_t sway;
    std::uint8_t padding[3];
};

WeldKey key_of(const Vertex& vertex) {
    WeldKey key{};
    std::memcpy(key.position, vertex.position, sizeof key.position);
    std::memcpy(key.color, vertex.color, sizeof key.color);
    key.sway = vertex.normal[3];
    return key;
}

}

MeshData simplify(const MeshData& source, float triangle_ratio) {
    if (source.indices.size() < 3) return source;

    std::vector<WeldKey> keys;
    keys.reserve(source.vertices.size());
    for (const Vertex& vertex : source.vertices) keys.push_back(key_of(vertex));

    std::vector<unsigned int> wide(source.indices.begin(), source.indices.end());
    std::vector<unsigned int> remap(source.vertices.size());
    const std::size_t unique = meshopt_generateVertexRemap(remap.data(), wide.data(), wide.size(), keys.data(), keys.size(), sizeof(WeldKey));

    std::vector<unsigned int> welded(wide.size());
    meshopt_remapIndexBuffer(welded.data(), wide.data(), wide.size(), remap.data());

    std::vector<Vertex> representatives(unique);
    std::vector<bool> filled(unique, false);
    std::vector<float> positions(unique * 3), colors(unique * kColorChannels);
    for (std::size_t i = 0; i < source.vertices.size(); ++i) {
        const std::size_t slot = remap[i];
        if (filled[slot]) continue;
        filled[slot] = true;
        representatives[slot] = source.vertices[i];
        for (std::size_t k = 0; k < 3; ++k) positions[slot * 3 + k] = source.vertices[i].position[k];
        for (std::size_t k = 0; k < kColorChannels; ++k) colors[slot * kColorChannels + k] = static_cast<float>(source.vertices[i].color[k]) / 255.0f;
    }

    const std::array<float, kColorChannels> weights = {kColorWeight, kColorWeight, kColorWeight};
    const auto triangles = static_cast<float>(welded.size() / 3);
    const std::size_t target = std::max<std::size_t>(3, static_cast<std::size_t>(triangles * triangle_ratio) * 3);

    std::vector<unsigned int> reduced(welded.size());
    const std::size_t kept = meshopt_simplifyWithAttributes(reduced.data(), welded.data(), welded.size(), positions.data(), unique, 3 * sizeof(float), colors.data(),
                                                            kColorChannels * sizeof(float), weights.data(), kColorChannels, nullptr, target, kTargetError, 0, nullptr);
    reduced.resize(kept);

    constexpr std::uint32_t kUnmapped = ~0u;
    std::vector<std::uint32_t> compact(unique, kUnmapped);
    MeshData out;
    out.indices.reserve(kept);
    for (const unsigned int index : reduced) {
        if (compact[index] == kUnmapped) {
            compact[index] = static_cast<std::uint32_t>(out.vertices.size());
            out.vertices.push_back(representatives[index]);
        }
        out.indices.push_back(static_cast<std::uint16_t>(compact[index]));
    }
    return flatten(out);
}

}
