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

bool read_modal(WrenVM* vm, int slot, audio::Modal& out) {
    const int count = wrenGetListCount(vm, slot);
    if (count < 7 || (count - 4) % 3 != 0 || static_cast<std::size_t>((count - 4) / 3) > audio::kMaxModes) {
        fail(vm, "modes needs 1 to 64 entries of [hz, decay, volume]");
        return false;
    }
    std::vector<double> values;
    for (int i = 1; i < count; ++i) {
        double value = 0;
        wrenGetListElement(vm, slot, i, 3);
        if (!require_finite(vm, 3, value)) return false;
        values.push_back(value);
    }
    const auto within = [&](double value, double low, double high, const char* message) {
        if (value >= low && value <= high) return true;
        fail(vm, message);
        return false;
    };
    if (!within(values[0], 0.0005, 0.02, "strike must be 0.0005..0.02 seconds") || !within(values[1], 0.0, 1.0, "hardness must be 0..1") ||
        !within(values[2], 0.0, 100.0, "volume must be 0..100")) return false;
    out.strike = static_cast<float>(values[0]);
    out.hardness = static_cast<float>(values[1]);
    out.volume = static_cast<float>(values[2] / 100.0);
    for (std::size_t i = 3; i < values.size(); i += 3) {
        if (!within(values[i], 20.0, 19000.0, "a mode frequency must be 20..19000 Hz") || !within(values[i + 1], 0.001, 3.0, "a mode decay must be 0.001..3 seconds") ||
            !within(values[i + 2], 0.0, 1000.0, "a mode volume must be 0..1000")) return false;
        out.modes.push_back({static_cast<float>(values[i]), static_cast<float>(values[i + 1]), static_cast<float>(values[i + 2])});
    }
    return true;
}

void audio_synth(WrenVM* vm) {
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_LIST || wrenGetListCount(vm, 1) == 0) return fail(vm, "a sound needs at least one step");
    constexpr std::array<std::string_view, 5> kWaves{"square", "sine", "saw", "triangle", "noise"};
    wrenEnsureSlots(vm, 4);
    std::vector<std::int16_t> samples;
    for (int step = 0; step < wrenGetListCount(vm, 1); ++step) {
        wrenGetListElement(vm, 1, step, 2);
        if (wrenGetSlotType(vm, 2) != WREN_TYPE_LIST || wrenGetListCount(vm, 2) == 0) return fail(vm, "broken sound step");
        std::string wave;
        wrenGetListElement(vm, 2, 0, 3);
        if (!require_text(vm, 3, wave)) return;
        if (wave == "modal") {
            audio::Modal modal;
            if (!read_modal(vm, 2, modal)) return;
            const auto part = audio::synthesize(modal);
            samples.insert(samples.end(), part.begin(), part.end());
            if (samples.size() / 2 > audio::kMaxSoundFrames) return fail(vm, "a sound can last at most 60 seconds");
            continue;
        }
        if (wrenGetListCount(vm, 2) != 12) return fail(vm, "broken sound step");
        const auto found = std::find(kWaves.begin(), kWaves.end(), wave);
        if (found == kWaves.end()) return fail(vm, "wave must be square, sine, saw, triangle or noise");
        float values[11];
        for (int i = 0; i < 11; ++i) {
            double value = 0;
            wrenGetListElement(vm, 2, i + 1, 3);
            if (!require_finite(vm, 3, value)) return;
            values[i] = static_cast<float>(value);
        }
        const audio::Effect effect{static_cast<audio::Wave>(found - kWaves.begin()), values[0], values[1], values[2], values[3], values[4], values[5] / 100.0f, values[6], values[7], values[8], values[9], values[10]};
        const auto part = audio::synthesize(effect);
        samples.insert(samples.end(), part.begin(), part.end());
        if (samples.size() / 2 > audio::kMaxSoundFrames) return fail(vm, "a sound can last at most 60 seconds");
    }
    auto id = mixer_of(vm).add(std::move(samples));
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

void audio_adjust(WrenVM* vm) {
    audio::SoundId id = 0;
    double volume = 0, pan = 0, pitch = 0;
    if (!require_sound(vm, 1, id) || !require_finite(vm, 2, volume) || !require_finite(vm, 3, pan) || !require_finite(vm, 4, pitch)) return;
    mixer_of(vm).adjust(id, static_cast<float>(volume / 100.0), static_cast<float>(pan), static_cast<float>(pitch));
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

template <int Count>
void midi_fields(WrenVM* vm) {
    std::string type;
    double channel = 0;
    std::array<double, Count> given{};
    if (!require_text(vm, 1, type) || !require_finite(vm, 2, channel)) return;
    std::array<int, Count> values{};
    for (int i = 0; i < Count; ++i) {
        if (!require_finite(vm, 3 + i, given[i])) return;
        values[i] = static_cast<int>(std::clamp(given[i], -1.0, 65536.0));
    }
    auto message = assets::midi_record(type, static_cast<int>(std::clamp(channel, -1.0, 16.0)), values);
    if (!message) return fail(vm, "midi: " + message.error());
    if (auto ok = mixer_of(vm).midi({message->bytes.data(), message->size}); !ok) return fail(vm, ok.error());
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
    table.add(true, "Audio", "synth_(_)", audio_synth);
    table.add(true, "Audio", "play_(_,_,_,_,_,_,_)", audio_play);
    table.add(true, "Audio", "adjust_(_,_,_,_)", audio_adjust);
    table.add(true, "Audio", "music_(_,_,_)", audio_music);
    table.add(true, "Audio", "stop_(_)", audio_stop);
    table.add(true, "Audio", "pause_(_,_)", audio_pause);
    table.add(true, "Audio", "loop_(_,_)", audio_loop);
    table.add(true, "Audio", "volume_(_,_)", audio_volume);
    table.add(true, "Audio", "midi(_)", midi_csv);
    table.add(true, "Audio", "midi(_,_,_)", midi_fields<1>);
    table.add(true, "Audio", "midi(_,_,_,_)", midi_fields<2>);
}

}
