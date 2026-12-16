#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa {

Result<std::vector<std::uint8_t>> read_file(const std::filesystem::path& path);
Result<std::string> read_text(const std::filesystem::path& path);

}
