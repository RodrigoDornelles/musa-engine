#include "common.hpp"

#include <array>
#include <cmath>

#include "musa-engine/backend/formats/audio/midicsv.hpp"

namespace musa::script {

namespace {

audio::Mixer& mixer_of(WrenVM* vm) { return vm_of(vm).host().audio; }

bool require_finite(WrenVM* vm, int slot, double& out) {
    if (!require_number(vm, slot, out)) return false;
    if (std::isfinite(out)) return true;
    fail(vm, "expected a finite number");
    return false;
}

bool require_asset(WrenVM* vm, int slot, std::string& key, std::vector<std::uint8_t>* bytes) {
    std::string relative;
    if (!require_text(vm, slot, relative)) return false;
    auto path = resolve(vm_of(vm).host(), relative);
    if (!path) {
        fail(vm, path.error());
        return false;
    }
    key = path->lexically_normal().generic_string();
    if (!bytes) return true;
    auto read = read_file(*path);
    if (!read) {
        fail(vm, read.error());
        return false;
    }
    *bytes = std::move(*read);
    return true;
}

bool require_bool(WrenVM* vm, int slot, bool& out) {
    if (wrenGetSlotType(vm, slot) != WREN_TYPE_BOOL) {
        fail(vm, "expected true or false");
        return false;
    }
    out = wrenGetSlotBool(vm, slot);
    return true;
}

bool require_sound(WrenVM* vm, int slot, audio::SoundId& out) {
    double id = 0;
    if (!require_finite(vm, slot, id)) return false;
    if (id >= 1 && id <= audio::kMaxSounds) {
        out = static_cast<audio::SoundId>(id);
        return true;
    }
    fail(vm, "no such sound");
    return false;
}

void audio_load(WrenVM* vm) {
    std::string key;
    bool stream = false;
    if (!require_bool(vm, 2, stream) || !require_asset(vm, 1, key, nullptr)) return;
    if (const audio::SoundId id = mixer_of(vm).find(key, stream)) return wrenSetSlotDouble(vm, 0, id);
    std::vector<std::uint8_t> bytes;
    if (!require_asset(vm, 1, key, &bytes)) return;
    auto id = mixer_of(vm).load(key, std::move(bytes), stream);
    if (!id) return fail(vm, key + ": " + id.error());
    wrenSetSlotDouble(vm, 0, *id);
}

void audio_synth(WrenVM* vm) {
    std::string wave;
    if (!require_text(vm, 1, wave)) return;
    constexpr std::array<std::string_view, 5> kWaves{"square", "sine", "saw", "triangle", "noise"};
    const auto found = std::find(kWaves.begin(), kWaves.end(), wave);
    if (found == kWaves.end()) return fail(vm, "wave must be square, sine, saw, triangle or noise");
    double values[7];
    for (int i = 0; i < 7; ++i) {
        if (!require_finite(vm, i + 2, values[i])) return;
    }
    const auto f = [&](int i) { return static_cast<float>(values[i]); };
    const audio::Effect effect{static_cast<audio::Wave>(found - kWaves.begin()), f(0), f(1), f(2), f(3), f(4), f(5) / 100.0f, f(6)};
    auto id = mixer_of(vm).add(audio::synthesize(effect));
    if (!id) return fail(vm, id.error());
    wrenSetSlotDouble(vm, 0, *id);
}

void audio_play(WrenVM* vm) {
    audio::SoundId id = 0;
    audio::Play how;
    double volume = 0, pan = 0, pitch = 0, limit = 0;
    if (!require_sound(vm, 1, id) || !require_text(vm, 2, how.group) || !require_finite(vm, 3, volume) || !require_finite(vm, 4, pan) ||
        !require_finite(vm, 5, pitch) || !require_bool(vm, 6, how.loop) || !require_finite(vm, 7, limit)) return;
    how.volume = static_cast<float>(volume / 100.0);
    how.pan = static_cast<float>(pan);
    how.pitch = static_cast<float>(pitch);
    how.limit = static_cast<std::size_t>(std::clamp(limit, 0.0, static_cast<double>(audio::kMaxVoices)));
    mixer_of(vm).play(id, how);
}

void audio_music(WrenVM* vm) {
    audio::SoundId id = 0;
    double volume = 0;
    bool loop = false;
    if (!require_sound(vm, 1, id) || !require_finite(vm, 2, volume) || !require_bool(vm, 3, loop)) return;
    if (auto ok = mixer_of(vm).music(id, static_cast<float>(volume / 100.0), loop); !ok) return fail(vm, ok.error());
}

void audio_stop(WrenVM* vm) {
    audio::SoundId id = 0;
    if (require_sound(vm, 1, id)) mixer_of(vm).stop(id);
}

void audio_pause(WrenVM* vm) {
    audio::SoundId id = 0;
    bool paused = false;
    if (require_sound(vm, 1, id) && require_bool(vm, 2, paused)) mixer_of(vm).pause(id, paused);
}

void audio_loop(WrenVM* vm) {
    audio::SoundId id = 0;
    bool loop = false;
    if (require_sound(vm, 1, id) && require_bool(vm, 2, loop)) mixer_of(vm).loop(id, loop);
}

void audio_volume(WrenVM* vm) {
    std::string group;
    double volume = 0;
    if (require_text(vm, 1, group) && require_finite(vm, 2, volume)) mixer_of(vm).volume(group, static_cast<float>(volume / 100.0));
}

void midi_csv(WrenVM* vm) {
    std::string text;
    if (!require_text(vm, 1, text)) return;
    auto messages = assets::parse_midicsv(text);
    if (!messages) return fail(vm, "midi csv: " + messages.error());
    for (const assets::MidiMessage& message : *messages) {
        if (auto ok = mixer_of(vm).midi({message.bytes.data(), message.size}); !ok) return fail(vm, ok.error());
    }
}

}

void register_audio(Table& table) {
    table.add(true, "Audio", "load_(_,_)", audio_load);
    table.add(true, "Audio", "synth_(_,_,_,_,_,_,_,_)", audio_synth);
    table.add(true, "Audio", "play_(_,_,_,_,_,_,_)", audio_play);
    table.add(true, "Audio", "music_(_,_,_)", audio_music);
    table.add(true, "Audio", "stop_(_)", audio_stop);
    table.add(true, "Audio", "pause_(_,_)", audio_pause);
    table.add(true, "Audio", "loop_(_,_)", audio_loop);
    table.add(true, "Audio", "volume_(_,_)", audio_volume);
    table.add(true, "Audio", "midi(_)", midi_csv);
}

}
