#pragma once

#include <filesystem>

#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

Result<void> extract_zip(const std::filesystem::path& archive, const std::filesystem::path& destination);

}
