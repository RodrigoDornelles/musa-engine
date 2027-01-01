#include "musa-engine/backend/assets/strip.hpp"

#include <algorithm>
#include <cstring>
#include <numeric>

namespace musa::assets {

namespace {

constexpr std::size_t kMaxStrip = 65535;

bool third(const std::uint16_t* triangle, std::uint16_t a, std::uint16_t b, std::uint16_t& out) {
    for (int i = 0; i < 3; ++i) {
        if (triangle[i] != a) continue;
        for (int j = 0; j < 3; ++j) {
            if (j == i || triangle[j] != b) continue;
            out = triangle[3 - i - j];
            return true;
        }
    }
    return false;
}

std::size_t reach(const std::uint16_t* triangles, std::size_t count, std::uint16_t a, std::uint16_t b) {
    std::size_t length = 1;
    std::uint16_t next = 0;
    while (length < count && length < kMaxStrip && third(triangles + length * 3, a, b, next)) {
        a = b;
        b = next;
        ++length;
    }
    return length;
}

}

std::vector<std::uint16_t> welded_indices(const MeshData& mesh) {
    const std::vector<Vertex>& vertices = mesh.vertices;
    std::vector<std::uint32_t> order(vertices.size());
    std::iota(order.begin(), order.end(), 0u);
    const auto compare = [&](std::uint32_t a, std::uint32_t b) { return std::memcmp(&vertices[a], &vertices[b], sizeof(Vertex)); };
    std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        const int difference = compare(a, b);
        return difference != 0 ? difference < 0 : a < b;
    });
    std::vector<std::uint16_t> same(vertices.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        same[order[i]] = i && compare(order[i - 1], order[i]) == 0 ? same[order[i - 1]] : static_cast<std::uint16_t>(order[i]);
    }
    std::vector<std::uint16_t> out(mesh.indices.size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = same[mesh.indices[i]];
    return out;
}

void stripify(const std::vector<std::uint16_t>& indices, Strips& out) {
    out.indices.clear();
    out.lengths.clear();
    const std::size_t count = indices.size() / 3;
    for (std::size_t first = 0; first < count;) {
        const std::uint16_t* triangle = indices.data() + first * 3;
        std::uint16_t best[3] = {triangle[0], triangle[1], triangle[2]};
        std::size_t length = 1;
        for (int start = 0; first + 1 < count && start < 3; ++start) {
            std::uint16_t a = triangle[(start + 1) % 3], b = triangle[(start + 2) % 3], unused = 0;
            if (!third(triangle + 3, a, b, unused)) continue;
            for (int turn = 0; turn < 2; ++turn, std::swap(a, b)) {
                const std::size_t reached = reach(triangle, count - first, a, b);
                if (reached <= length) continue;
                length = reached;
                best[0] = triangle[start], best[1] = a, best[2] = b;
            }
        }
        out.indices.insert(out.indices.end(), best, best + 3);
        for (std::size_t i = 1; i < length; ++i) {
            const std::size_t size = out.indices.size();
            std::uint16_t next = 0;
            third(triangle + i * 3, out.indices[size - 2], out.indices[size - 1], next);
            out.indices.push_back(next);
        }
        out.lengths.push_back(static_cast<std::uint16_t>(length));
        first += length;
    }
}

}
