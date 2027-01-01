#include "musa-engine/infrastructure/dreamcast/sounds.hpp"

#include <algorithm>
#include <vector>

#include <dc/sound/aica_comm.h>
#include <dc/sound/sfxmgr.h>

#include "musa-engine/infrastructure/dreamcast/aica.hpp"

namespace musa::audio::dreamcast {

namespace {

constexpr std::size_t kLongestSample = 65534;

int pan_of(float pan) { return std::clamp(128 + static_cast<int>(pan * 127.0f), 0, 255); }

}

Sounds::~Sounds() {
    for (Voice& voice : voices_) {
        halt(voice);
        if (voice.chip >= 0) snd_sfx_chn_free(voice.chip);
    }
    for (const auto& [id, sample] : samples_) snd_sfx_unload(static_cast<sfxhnd_t>(sample.handle));
}

bool Sounds::ready() {
    if (ready_) return true;
    for (Voice& voice : voices_) {
        if (voice.chip < 0) voice.chip = snd_sfx_chn_alloc();
        if (voice.chip < 0) return false;
    }
    ready_ = true;
    return true;
}

bool Sounds::store(std::uint32_t id, std::span<const std::int16_t> stereo, unsigned rate) {
    const std::size_t frames = stereo.size() / 2;
    if (!frames || frames > kLongestSample || !ready()) return false;
    std::vector<std::int16_t> staging((frames + 15) / 16 * 16 + 16, 0);
    auto* mono = staging.data() + (32 - reinterpret_cast<std::uintptr_t>(staging.data()) % 32) % 32 / 2;
    for (std::size_t i = 0; i < frames; ++i) mono[i] = static_cast<std::int16_t>((stereo[i * 2] + stereo[i * 2 + 1]) / 2);
    const sfxhnd_t handle = snd_sfx_load_raw_buf(reinterpret_cast<char*>(mono), (frames * 2 + 31) / 32 * 32, rate, 16, 1);
    if (handle == SFXHND_INVALID) return false;
    samples_[id] = {handle, static_cast<std::uint32_t>(frames), rate};
    return true;
}

int Sounds::frequency_of(const Voice& voice) const {
    const float rate = static_cast<float>(samples_.at(voice.id).rate);
    return static_cast<int>(rate * std::clamp(voice.pitch, 0.05f, 8.0f));
}

int Sounds::volume_of(const Voice& voice) const {
    if (voice.paused) return 0;
    const auto gain = [&](const std::string& group) {
        const auto found = levels_.find(group);
        return found == levels_.end() ? 1.0f : found->second;
    };
    return std::clamp(static_cast<int>(std::clamp(voice.volume, 0.0f, 1.0f) * gain("master") * gain(voice.group) * 255.0f), 0, 255);
}

void Sounds::start(Voice& voice) {
    const Sample& sample = samples_.at(voice.id);
    sfx_play_data_t data{};
    data.chn = voice.chip;
    data.idx = static_cast<sfxhnd_t>(sample.handle);
    data.vol = volume_of(voice);
    data.pan = pan_of(voice.pan);
    data.freq = frequency_of(voice);
    data.loop = voice.loop;
    data.loopend = voice.loop ? sample.frames : 0;
    voice.remaining = static_cast<float>(sample.frames);
    snd_sfx_play_ex(&data);
}

void Sounds::refresh(const Voice& voice) {
    update_channel(voice.chip, AICA_CH_UPDATE_SET_FREQ | AICA_CH_UPDATE_SET_VOL | AICA_CH_UPDATE_SET_PAN, frequency_of(voice), volume_of(voice), pan_of(voice.pan));
}

void Sounds::halt(Voice& voice) {
    if (!voice.id) return;
    voice.id = 0;
    snd_sfx_stop(voice.chip);
}

void Sounds::play(std::uint32_t id, const std::string& group, float volume, float pan, float pitch, bool loop, std::size_t limit) {
    if (!samples_.contains(id)) return;
    const auto older = [](const Voice* best, const Voice& voice) { return !best || voice.age < best->age; };
    std::size_t playing = 0;
    Voice* oldest = nullptr;
    for (Voice& voice : voices_) {
        if (!voice.id || voice.group != group) continue;
        ++playing;
        if (older(oldest, voice)) oldest = &voice;
    }
    Voice* chosen = playing >= limit ? oldest : nullptr;
    for (Voice& voice : voices_) {
        if (!chosen && !voice.id) chosen = &voice;
    }
    for (Voice& voice : voices_) {
        if (!chosen && !voice.loop) chosen = &voice;
    }
    if (!chosen) chosen = &voices_[0];
    halt(*chosen);
    chosen->id = id;
    chosen->group = group;
    chosen->volume = volume;
    chosen->pan = pan;
    chosen->pitch = pitch;
    chosen->loop = loop;
    chosen->paused = false;
    chosen->age = ++clock_;
    start(*chosen);
}

void Sounds::adjust(std::uint32_t id, float volume, float pan, float pitch) {
    for (Voice& voice : voices_) {
        if (voice.id != id) continue;
        voice.volume = volume;
        voice.pan = pan;
        voice.pitch = pitch;
        refresh(voice);
    }
}

void Sounds::stop(std::uint32_t id) {
    for (Voice& voice : voices_) {
        if (voice.id == id) halt(voice);
    }
}

void Sounds::pause(std::uint32_t id, bool paused) {
    for (Voice& voice : voices_) {
        if (voice.id != id) continue;
        voice.paused = paused;
        refresh(voice);
    }
}

void Sounds::loop(std::uint32_t id, bool value) {
    for (Voice& voice : voices_) {
        if (voice.id != id || voice.loop == value) continue;
        voice.loop = value;
        if (!value) halt(voice);
        else start(voice);
    }
}

void Sounds::level(const std::string& group, float gain) {
    levels_[group] = gain;
    for (const Voice& voice : voices_) {
        if (voice.id) refresh(voice);
    }
}

void Sounds::update(float seconds) {
    for (Voice& voice : voices_) {
        if (!voice.id || voice.loop) continue;
        voice.remaining -= seconds * static_cast<float>(frequency_of(voice));
        if (voice.remaining <= 0.0f) voice.id = 0;
    }
}

}
