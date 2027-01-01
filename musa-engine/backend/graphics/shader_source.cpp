#include "musa-engine/backend/graphics/shader_source.hpp"

namespace musa::graphics {

Result<assets::ShaderData> split_shader(std::string_view text) {
    constexpr std::string_view kVertex = "//@vertex", kFragment = "//@fragment";
    const std::size_t v = text.find(kVertex), f = text.find(kFragment);
    if (v == std::string_view::npos || f == std::string_view::npos) return failure("a shader file needs //@vertex and //@fragment sections");
    assets::ShaderData data;
    if (v < f) {
        data.vertex = std::string{text.substr(v + kVertex.size(), f - v - kVertex.size())};
        data.fragment = std::string{text.substr(f + kFragment.size())};
    } else {
        data.fragment = std::string{text.substr(f + kFragment.size(), v - f - kFragment.size())};
        data.vertex = std::string{text.substr(v + kVertex.size())};
    }
    return data;
}

}
