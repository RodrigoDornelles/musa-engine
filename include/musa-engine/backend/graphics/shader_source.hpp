#pragma once

#include <string_view>

#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/common/result/result.hpp"

namespace musa::graphics {

Result<assets::ShaderData> split_shader(std::string_view text);

}
