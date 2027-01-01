#include "musa-engine/infrastructure/dreamcast/music.hpp"
#include "musa-engine/infrastructure/dreamcast/aica.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <kos.h>
#include <dc/sound/aica_comm.h>
#include <dc/sound/sfxmgr.h>
#include <dc/sound/sound.h>

namespace musa::audio::dreamcast {

namespace {

constexpr unsigned kVoices = 44;
constexpr unsigned kChorusThreshold = 64;
constexpr float kChorusCents = 9.0f;
constexpr int kChorusSpread = 48;
constexpr float kChorusShare = 0.75f;

constexpr std::uint32_t lfo(unsigned rate, unsigned pitch, unsigned amplitude) {
    constexpr unsigned kTriangle = 2;
    return rate << 10 | kTriangle << 8 | pitch << 5 | kTriangle << 3 | amplitude;
}

constexpr std::uint32_t kLeadLfo = lfo(19, 1, 0);
constexpr std::uint32_t kPadLfo = lfo(15, 1, 1);

std::uint32_t lfo_of(unsigned program) {
    if (program >= 80 && program < 88) return kLeadLfo;
    if ((program >= 48 && program < 56) || (program >= 88 && program < 96)) return kPadLfo;
    return 0;
}

constexpr unsigned kEchoThreshold = 100;
constexpr float kEchoDelay = 0.14f;
constexpr float kEchoShare = 0.3f;
constexpr unsigned kDrumChannel = 9;
constexpr std::uint16_t kLooped = 0x0001;
constexpr std::uint16_t kNoise = 0x0002;
constexpr std::uint16_t kOneShot = 0x0008;
constexpr std::uint16_t kKeyGroup = 0x7f00;
constexpr std::uint16_t kLastRegion = 0x8000;
constexpr float kOutputRate = 44100.0f;
constexpr float kEnvelopeStep = 256.0f / kOutputRate;
constexpr float kFull = 32767.0f;
constexpr float kSilent = 64.0f;
constexpr float kMasterVolume = 220.0f;
constexpr float kBendCents = 200.0f;

struct Reader {
    const std::uint8_t* at;

    template <class T>
    T next() {
        T value;
        std::memcpy(&value, at, sizeof value);
        at += sizeof value;
        return value;
    }
};

}

Music::~Music() {
    for (Voice& voice : voices_) {
        stop(voice);
        snd_sfx_chn_free(voice.chip);
    }
    for (const unsigned long sample : samples_) {
        if (sample) snd_sfx_unload(static_cast<sfxhnd_t>(sample));
    }
}

Result<void> Music::load(const std::uint8_t* bank) {
    Reader in{bank};
    if (in.next<std::uint32_t>() != 0x4254574du) return failure("dreamcast: not a sound bank");
    const auto regions = in.next<std::uint32_t>();
    const auto articulations = in.next<std::uint32_t>();
    const auto waves = in.next<std::uint32_t>();
    for (auto& program : programs_) program = in.next<std::uint16_t>();
    drums_ = in.next<std::uint32_t>();

    regions_.resize(regions);
    for (Region& region : regions_) {
        region.flags = in.next<std::uint16_t>();
        region.low = in.next<std::uint8_t>();
        region.high = in.next<std::uint8_t>();
        region.tuning = in.next<std::int16_t>();
        region.gain = in.next<std::uint16_t>();
        region.loop_start = in.next<std::uint32_t>();
        region.loop_end = in.next<std::uint32_t>();
        region.wave = in.next<std::uint16_t>();
        region.articulation = in.next<std::uint16_t>();
    }
    articulations_.resize(articulations);
    for (Articulation& articulation : articulations_) {
        articulation.attack = in.next<std::int16_t>();
        articulation.decay = in.next<std::int16_t>();
        articulation.sustain = in.next<std::int16_t>();
        articulation.release = in.next<std::int16_t>();
        articulation.pan = in.next<std::int32_t>();
    }

    struct Wave {
        std::uint32_t offset;
        std::uint32_t length;
    };
    std::vector<Wave> table(waves);
    for (Wave& wave : table) {
        wave.offset = in.next<std::uint32_t>();
        wave.length = in.next<std::uint32_t>();
    }

    std::vector<std::int16_t> staging;
    samples_.resize(waves);
    lengths_.resize(waves);
    for (std::size_t i = 0; i < table.size(); ++i) {
        const std::size_t length = std::min<std::size_t>(table[i].length, 65534);
        if (!length) continue;
        staging.assign((length + 15) / 16 * 16 + 16, 0);
        auto* aligned = staging.data() + (32 - reinterpret_cast<std::uintptr_t>(staging.data()) % 32) % 32 / 2;
        std::memcpy(aligned, in.at + table[i].offset * 2, length * 2);
        lengths_[i] = static_cast<std::uint32_t>(length);
        const std::size_t bytes = (length * 2 + 31) / 32 * 32;
        samples_[i] = snd_sfx_load_raw_buf(reinterpret_cast<char*>(aligned), bytes, static_cast<std::uint32_t>(kOutputRate), 16, 1);
        if (samples_[i] == SFXHND_INVALID) return failure("dreamcast: out of sound memory");
    }

    voices_.reserve(kVoices);
    for (unsigned i = 0; i < kVoices; ++i) {
        const int chip = snd_sfx_chn_alloc();
        if (chip < 0) break;
        Voice voice;
        voice.chip = chip;
        voices_.push_back(voice);
    }
    return {};
}

void Music::send(std::span<const std::uint8_t> message) {
    if (message.empty() || message[0] < 0x80 || message[0] >= 0xf0) return;
    const unsigned kind = message[0] & 0xf0;
    const unsigned index = message[0] & 0x0f;
    Channel& channel = channels_[index];
    const unsigned first = message.size() > 1 ? message[1] & 0x7f : 0;
    const unsigned second = message.size() > 2 ? message[2] & 0x7f : 0;

    if (kind == 0x90 && second) return note_on(index, first, second);
    if (kind == 0x80 || kind == 0x90) return note_off(index, first);
    if (kind == 0xc0) {
        channel.program = static_cast<std::uint8_t>(first);
        return;
    }
    if (kind == 0xe0) {
        channel.bend = static_cast<int>(second << 7 | first) - 8192;
        return;
    }
    if (kind != 0xb0) return;
    if (first == 7) channel.volume = static_cast<std::uint8_t>(second);
    else if (first == 10) channel.pan = static_cast<std::uint8_t>(second);
    else if (first == 11) channel.expression = static_cast<std::uint8_t>(second);
    else if (first == 91) channel.reverb = static_cast<std::uint8_t>(second);
    else if (first == 93) channel.chorus = static_cast<std::uint8_t>(second);
    else if (first == 64) {
        channel.pedal = second >= 64;
        if (channel.pedal) return;
        for (Voice& voice : voices_) {
            if (voice.stage != Stage::Off && voice.channel == index && !voice.held) release(voice);
        }
    } else if (first == 121) {
        channel.expression = 127;
        channel.pedal = false;
        channel.bend = 0;
    } else if (first == 120 || first == 123) {
        std::erase_if(echoes_, [index](const Echo& echo) { return echo.channel == index; });
        for (Voice& voice : voices_) {
            if (voice.stage == Stage::Off || voice.channel != index) continue;
            if (first == 120) stop(voice);
            else release(voice);
        }
    }
}

const Music::Region* Music::find(unsigned channel, unsigned note) const {
    std::size_t at = channel == kDrumChannel ? drums_ : programs_[channels_[channel].program];
    for (; at < regions_.size(); ++at) {
        const Region& region = regions_[at];
        if (note >= region.low && note <= region.high) return &region;
        if (region.flags & kLastRegion) break;
    }
    return nullptr;
}

void Music::note_on(unsigned channel, unsigned note, unsigned velocity) {
    const Region* region = find(channel, note);
    if (!region || voices_.empty() || region->wave >= samples_.size() || !samples_[region->wave]) return;

    for (Voice& voice : voices_) {
        if (voice.stage == Stage::Off || voice.channel != channel) continue;
        const bool same_group = (region->flags & kKeyGroup) && (region->flags & kKeyGroup) == (voice.region->flags & kKeyGroup);
        if (same_group || voice.note == note) stop(voice);
    }
    Voice* chosen = &voices_[0];
    for (Voice& voice : voices_) {
        if (voice.stage == Stage::Off) {
            chosen = &voice;
            break;
        }
        if (voice.echo != chosen->echo) {
            if (voice.echo) chosen = &voice;
            continue;
        }
        const bool fading = voice.stage == Stage::Release;
        const bool chosen_fading = chosen->stage == Stage::Release;
        if (fading != chosen_fading ? fading : voice.age < chosen->age) chosen = &voice;
    }
    stop(*chosen);

    if (channel != kDrumChannel && channels_[channel].reverb >= kEchoThreshold) {
        echoes_.push_back({now_ + kEchoDelay, true, static_cast<std::uint8_t>(channel), static_cast<std::uint8_t>(note), static_cast<std::uint8_t>(velocity)});
    }

    const bool wide = channel != kDrumChannel && channels_[channel].chorus >= kChorusThreshold;
    const auto spare = std::find_if(voices_.begin(), voices_.end(), [&](const Voice& voice) { return &voice != chosen && voice.stage == Stage::Off; });
    if (!wide || spare == voices_.end()) return start(*chosen, *region, channel, note, velocity, 0.0f, 0, 1.0f);
    start(*chosen, *region, channel, note, velocity, 0.0f, -kChorusSpread, kChorusShare);
    start(*spare, *region, channel, note, velocity, kChorusCents, kChorusSpread, kChorusShare);
}

void Music::start(Voice& voice, const Region& region, unsigned channel, unsigned note, unsigned velocity, float detune, int spread, float share) {
    const Articulation& articulation = articulations_[region.articulation];
    const bool instant = articulation.attack >= 4096;
    voice.stage = instant ? Stage::Decay : Stage::Attack;
    voice.channel = static_cast<std::uint8_t>(channel);
    voice.note = static_cast<std::uint8_t>(note);
    voice.velocity = static_cast<std::uint8_t>(velocity);
    voice.held = true;
    voice.region = &region;
    voice.detune = detune;
    voice.spread = spread;
    voice.share = share;
    voice.echo = false;
    voice.envelope = instant ? kFull : static_cast<float>(articulation.attack);
    voice.age = ++clock_;
    voice.frequency = frequency_of(voice);
    voice.volume = volume_of(voice);
    voice.pan = pan_of(voice);
    const bool looped = (region.flags & (kLooped | kNoise)) != 0 && region.loop_end > region.loop_start;
    voice.remaining = looped ? -1.0f : static_cast<float>(lengths_[region.wave]) / static_cast<float>(std::max(voice.frequency, 1));

    sfx_play_data_t data{};
    data.chn = voice.chip;
    data.idx = static_cast<sfxhnd_t>(samples_[region.wave]);
    data.vol = voice.volume;
    data.pan = voice.pan;
    data.freq = voice.frequency;
    data.loop = looped;
    data.loopstart = looped ? region.loop_start : 0;
    data.loopend = looped ? region.loop_end : 0;
    set_lfo(voice.chip, channel == kDrumChannel ? 0 : lfo_of(channels_[channel].program));
    snd_sfx_play_ex(&data);
}

void Music::repeat(const Echo& echo) {
    if (!echo.on) {
        for (Voice& voice : voices_) {
            if (voice.stage == Stage::Off || !voice.echo || voice.channel != echo.channel || voice.note != echo.note) continue;
            voice.held = false;
            if (!(voice.region->flags & kOneShot)) release(voice);
        }
        return;
    }
    const Region* region = find(echo.channel, echo.note);
    if (!region || region->wave >= samples_.size() || !samples_[region->wave]) return;
    const auto spare = std::find_if(voices_.begin(), voices_.end(), [](const Voice& voice) { return voice.stage == Stage::Off; });
    if (spare == voices_.end()) return;
    start(*spare, *region, echo.channel, echo.note, echo.velocity, 0.0f, 0, kEchoShare);
    spare->echo = true;
}

void Music::note_off(unsigned channel, unsigned note) {
    if (channel != kDrumChannel) echoes_.push_back({now_ + kEchoDelay, false, static_cast<std::uint8_t>(channel), static_cast<std::uint8_t>(note), 0});
    for (Voice& voice : voices_) {
        if (voice.stage == Stage::Off || voice.echo || voice.channel != channel || voice.note != note) continue;
        voice.held = false;
        if (!channels_[channel].pedal && !(voice.region->flags & kOneShot)) release(voice);
    }
}

void Music::release(Voice& voice) {
    if (voice.stage != Stage::Off) voice.stage = Stage::Release;
}

void Music::stop(Voice& voice) {
    if (voice.stage == Stage::Off) return;
    voice.stage = Stage::Off;
    snd_sfx_stop(voice.chip);
}

int Music::frequency_of(const Voice& voice) const {
    float cents = static_cast<float>(voice.region->tuning) + static_cast<float>(voice.note) * 100.0f + voice.detune;
    cents += static_cast<float>(channels_[voice.channel].bend) / 8192.0f * kBendCents;
    return std::clamp(static_cast<int>(kOutputRate * std::pow(2.0f, cents / 1200.0f)), 172, 352800);
}

int Music::volume_of(const Voice& voice) const {
    const Channel& channel = channels_[voice.channel];
    const float velocity = static_cast<float>(voice.velocity) / 127.0f;
    const float wheel = static_cast<float>(channel.volume) / 127.0f * static_cast<float>(channel.expression) / 127.0f;
    const float gain = static_cast<float>(voice.region->gain) / kFull;
    const float amplitude = velocity * velocity * wheel * wheel * gain * voice.envelope / kFull * level_ * voice.share;
    return std::clamp(static_cast<int>(amplitude * kMasterVolume), 0, 255);
}

int Music::pan_of(const Voice& voice) const {
    const int pan = static_cast<int>(channels_[voice.channel].pan) + static_cast<int>(articulations_[voice.region->articulation].pan);
    return std::clamp(pan * 2 + voice.spread, 0, 255);
}

void Music::update(float seconds) {
    now_ += seconds;
    std::size_t due = 0;
    while (due < echoes_.size() && echoes_[due].due <= now_) repeat(echoes_[due++]);
    echoes_.erase(echoes_.begin(), echoes_.begin() + static_cast<std::ptrdiff_t>(due));
    const float steps = seconds / kEnvelopeStep;
    for (Voice& voice : voices_) {
        if (voice.stage == Stage::Off) continue;
        const Articulation& articulation = articulations_[voice.region->articulation];
        if (voice.stage == Stage::Attack) {
            voice.envelope += static_cast<float>(articulation.attack) * steps;
            if (voice.envelope >= kFull) {
                voice.envelope = kFull;
                voice.stage = Stage::Decay;
            }
        } else if (voice.stage == Stage::Decay) {
            voice.envelope *= std::pow(static_cast<float>(articulation.decay) / 32768.0f, steps);
            if (voice.envelope <= static_cast<float>(articulation.sustain)) {
                voice.envelope = static_cast<float>(articulation.sustain);
                voice.stage = Stage::Sustain;
            }
        } else if (voice.stage == Stage::Release) {
            voice.envelope *= std::pow(static_cast<float>(articulation.release) / 32768.0f, steps);
        }
        if (voice.remaining > 0.0f && (voice.remaining -= seconds) <= 0.0f) voice.envelope = 0.0f;
        if (voice.stage != Stage::Attack && voice.envelope < kSilent) {
            stop(voice);
            continue;
        }

        const int frequency = frequency_of(voice), volume = volume_of(voice), pan = pan_of(voice);
        std::uint32_t changed = 0;
        if (frequency != voice.frequency) changed |= AICA_CH_UPDATE_SET_FREQ;
        if (volume != voice.volume) changed |= AICA_CH_UPDATE_SET_VOL;
        if (pan != voice.pan) changed |= AICA_CH_UPDATE_SET_PAN;
        if (!changed) continue;
        voice.frequency = frequency;
        voice.volume = volume;
        voice.pan = pan;
        update_channel(voice.chip, changed, frequency, volume, pan);
    }
}

unsigned Music::playing() const {
    return static_cast<unsigned>(std::count_if(voices_.begin(), voices_.end(), [](const Voice& voice) { return voice.stage != Stage::Off; }));
}

}
