#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <unordered_set>
#include <string_view>
#include <vector>

#include "musa-engine/assets/library.hpp"
#include "musa-engine/core/input.hpp"
#include "musa-engine/core/loader.hpp"
#include "musa-engine/math/random.hpp"
#include "musa-engine/net/session.hpp"
#include "musa-engine/render/scene.hpp"
#include "musa-engine/world/scatter.hpp"
#include "musa-engine/world/terrain.hpp"
#include "musa-engine/world/wind.hpp"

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
    std::filesystem::path script_dir;
    std::vector<std::filesystem::path> modules;
    std::vector<std::unique_ptr<world::Scatter>> scatters;
    std::vector<world::Wind> winds;
    world::Terrain terrain;
    std::unique_ptr<Loader> loader;
    std::unordered_set<std::uint64_t> failed_assets;
};

}
