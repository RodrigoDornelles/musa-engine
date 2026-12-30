#pragma once

#include <string>
#include <string_view>

#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/common/result/result.hpp"

namespace musa::render {

std::string vertex_prefix();
std::string fragment_prefix();
std::string lighting_prefix();
std::string fragment_minimal_prefix();
assets::ShaderData builtin_shader(assets::ShaderId id);
Result<assets::ShaderData> split_shader(std::string_view text);

}
