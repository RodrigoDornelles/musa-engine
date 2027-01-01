#include "musa-engine/infrastructure/dreamcast/aica.hpp"

#include <cstring>

#include <dc/g2bus.h>
#include <dc/sound/aica_comm.h>
#include <dc/sound/sound.h>

namespace musa::audio::dreamcast {

namespace {

constexpr std::uintptr_t kChannelRegisters = 0xa0700000u;
constexpr std::uintptr_t kChannelStride = 0x80u;
constexpr std::uintptr_t kLfoRegister = 0x1cu;

}

void set_lfo(int chip, std::uint32_t value) {
    g2_fifo_wait();
    g2_write_32(kChannelRegisters + static_cast<std::uintptr_t>(chip) * kChannelStride + kLfoRegister, value);
}

void update_channel(int chip, std::uint32_t changed, int frequency, int volume, int pan) {
    AICA_CMDSTR_CHANNEL(packet, header, channel);
    std::memset(packet, 0, sizeof packet);
    header->cmd = AICA_CMD_CHAN;
    header->size = AICA_CMDSTR_CHANNEL_SIZE;
    header->cmd_id = static_cast<unsigned long>(chip);
    channel->cmd = AICA_CH_CMD_UPDATE | changed;
    channel->freq = static_cast<unsigned long>(frequency);
    channel->vol = static_cast<unsigned long>(volume);
    channel->pan = static_cast<unsigned long>(pan);
    snd_sh4_to_aica(packet, header->size);
}

}
