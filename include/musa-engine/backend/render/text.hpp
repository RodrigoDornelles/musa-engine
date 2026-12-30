#pragma once

#include <span>

#include "musa-engine/backend/assets/text.hpp"
#include "musa-engine/backend/render/scene/scene.hpp"

namespace musa::render {

void append_text(Scene& scene, std::span<const assets::GlyphQuad> quads, const math::Vec4& color);

}
