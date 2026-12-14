#pragma once

#include <filesystem>
#include <functional>
#include <string_view>

#include "musa-engine/assets/library.hpp"
#include "musa-engine/core/input.hpp"
#include "musa-engine/math/random.hpp"
#include "musa-engine/net/session.hpp"
#include "musa-engine/render/scene.hpp"

namespace musa::script {

struct Host {
    assets::Library& library;
    render::Scene& scene;
    net::Session& session;
    std::filesystem::path root;
    std::function<void(std::string_view)> log;
    InputFrame input;
    InputFrame previous_input;
    math::Random random;
};

}
