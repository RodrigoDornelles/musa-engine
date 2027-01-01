#pragma once

#include <map>
#include <filesystem>
#include <functional>
#include <memory>
#include <unordered_set>
#include <string>
#include <string_view>
#include <vector>

#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/backend/audio/mixer.hpp"
#include "musa-engine/backend/assets/text.hpp"
#include "musa-engine/common/input/input.hpp"
#include "musa-engine/common/text/translations.hpp"
#include "musa-engine/core/task/loader.hpp"
#include "musa-engine/common/math/random.hpp"
#include "musa-engine/core/net/session.hpp"
#include "musa-engine/backend/graphics/scene.hpp"
#include "musa-engine/domain/physics/world.hpp"
#include "musa-engine/domain/world/scatter.hpp"
#include "musa-engine/domain/world/terrain.hpp"
#include "musa-engine/domain/world/wind.hpp"

namespace musa::script {

struct SetupEntry {
    std::string module;
    std::string class_name;
};

struct Host {
    assets::Library& library;
    graphics::Scene& scene;
    net::Session& session;
    std::filesystem::path root;
    std::function<void(std::string_view)> log;
    InputFrame input;
    InputFrame previous_input;
    math::Random random;
    std::vector<std::filesystem::path> modules;
    std::vector<std::filesystem::path> files;
    std::vector<SetupEntry> setups;
    std::vector<SetupEntry> pending_setups;
    std::vector<std::unique_ptr<world::Scatter>> scatters;
    std::vector<world::Wind> winds;
    world::Terrain terrain;
    std::unique_ptr<Loader> loader;
    std::unordered_set<std::uint64_t> failed_assets;
    assets::Fonts fonts;
    audio::Mixer audio;
    std::vector<std::unique_ptr<physics::World>> physics;
    std::uint32_t physics_epoch = 0;
    std::vector<std::uint32_t> physics_generations;
    bool high_quality = true;
    std::string device;
    std::map<std::string, std::string>* core_options = nullptr;
    std::size_t vm_limit = 0;
    std::size_t vm_used = 0;
    bool quit_requested = false;
    Translations translations{};
};

}
