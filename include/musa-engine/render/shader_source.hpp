#pragma once

#include <string>
#include <string_view>

#include "musa-engine/assets/library.hpp"
#include "musa-engine/core/result.hpp"

namespace musa::render {

const char* vertex_prefix();
const char* fragment_prefix();
const char* lighting_prefix();
const char* fragment_minimal_prefix();
std::string builtin_shader(assets::ShaderId id);
Result<assets::ShaderData> split_shader(std::string_view text);

}
