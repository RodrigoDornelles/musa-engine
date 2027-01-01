#pragma once

#include <cstdint>

namespace musa::audio::dreamcast {

void update_channel(int chip, std::uint32_t changed, int frequency, int volume, int pan);

}
