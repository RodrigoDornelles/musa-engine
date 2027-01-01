#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <string>

#include "musa-engine/common/result/result.hpp"

namespace musa::game {

struct Manifest {
    std::filesystem::path root;
    std::filesystem::path script;
    std::string scene_module;
    std::string scene_class;
    std::string name;
    unsigned width = 640;
    unsigned height = 480;
    std::string filter = "bilinear";
    std::string color = "32bpp";
    bool hot_reload = false;
    bool development = false;
    unsigned workers = 2;
    std::size_t capacity = 0;
    std::size_t wren_memory = 0;
    bool audio_use_fm = false;
    std::filesystem::path soundfont;
    std::map<std::string, std::string> core_options;
};

Result<Manifest> load_manifest(const std::filesystem::path& entry);

}
