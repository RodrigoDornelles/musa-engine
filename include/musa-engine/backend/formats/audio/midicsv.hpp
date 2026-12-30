#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

struct MidiMessage {
    std::array<std::uint8_t, 3> bytes{};
    std::size_t size = 0;
};

Result<std::vector<MidiMessage>> parse_midicsv(std::string_view text);

}
