#pragma once

#include <cstdint>

namespace musa::audio::dreamcast {

void set_lfo(int chip, std::uint32_t value);
void update_channel(int chip, std::uint32_t changed, int frequency, int volume, int pan);

}
