#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

Result<std::vector<std::uint8_t>> gunzip(std::span<const std::uint8_t> bytes, std::size_t limit);

}
