#pragma once

#include <string_view>

#include "musa-engine/assets/library.hpp"
#include "musa-engine/core/result.hpp"

namespace musa::render {

const char* vertex_prefix();
const char* fragment_prefix();
const char* default_shader();
Result<assets::ShaderData> split_shader(std::string_view text);

}
