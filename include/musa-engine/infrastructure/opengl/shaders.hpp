#pragma once

#include <string>

#include "musa-engine/backend/assets/library.hpp"

namespace musa::graphics {

std::string vertex_prefix();
std::string fragment_prefix();
std::string lighting_prefix();
std::string fragment_minimal_prefix();
assets::ShaderData builtin_shader(assets::ShaderId id);

}
