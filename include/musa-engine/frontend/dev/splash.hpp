#pragma once

#include "musa-engine/backend/graphics/scene.hpp"

namespace musa::game {

void hud_rect(graphics::Scene& scene, double x, double y, double width, double height, math::Vec4 color);
void draw_splash(graphics::Scene& scene);

}
