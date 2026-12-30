#include "musa-engine/backend/audio/synth.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "eas.h"
#include "eas_report.h"

namespace musa::audio {

namespace {

struct MemoryFile {
    Bytes bytes;
    EAS_FILE file{};

    EAS_FILE_LOCATOR locate() {
        file.handle = this;
        file.readAt = [](void* handle, void* out, int offset, int size) {
            const auto& data = *static_cast<MemoryFile*>(handle)->bytes;
            if (offset < 0 || size < 0 || static_cast<std::size_t>(offset) >= data.size()) return 0;
            const auto count = std::min<std::size_t>(static_cast<std::size_t>(size), data.size() - static_cast<std::size_t>(offset));
            std::memcpy(out, data.data() + offset, count);
            return static_cast<int>(count);
        };
        file.size = [](void* handle) { return static_cast<int>(static_cast<MemoryFile*>(handle)->bytes->size()); };
        return &file;
    }
};

}

struct Synth::State {
    EAS_DATA_HANDLE eas = nullptr;
    EAS_HANDLE live = nullptr;
    EAS_HANDLE song = nullptr;
    MemoryFile font;
    MemoryFile track;
    std::vector<EAS_PCM> block;
    std::size_t used = 0;

    ~State() {
        if (!eas) return;
        if (song) EAS_CloseFile(eas, song);
        if (live) EAS_CloseMIDIStream(eas, live);
        EAS_Shutdown(eas);
    }
};

Synth::Synth(std::unique_ptr<State> state) : state_{std::move(state)} {}
Synth::~Synth() = default;

Result<std::unique_ptr<Synth>> Synth::create(bool use_fm, Bytes soundfont) {
    EAS_SetDebugLevel(_EAS_SEVERITY_FATAL);
    auto state = std::make_unique<State>();
    if (EAS_Init(&state->eas) != EAS_SUCCESS) return failure("cannot start the synthesizer");
    const char* name = EAS_GetDefaultSoundLibrary(use_fm ? EAS_SNDLIB_FM : EAS_SNDLIB_WT);
    EAS_SNDLIB_HANDLE library = EAS_GetSoundLibrary(state->eas, name);
    if (!library || EAS_SetSoundLibrary(state->eas, nullptr, library) != EAS_SUCCESS) return failure("cannot select the sound library");
    if (soundfont && !soundfont->empty()) {
        state->font.bytes = std::move(soundfont);
        if (EAS_LoadDLSCollection(state->eas, nullptr, state->font.locate()) != EAS_SUCCESS) return failure("cannot load the soundfont (.sf2 or .dls expected)");
    }
    if (EAS_OpenMIDIStream(state->eas, &state->live, nullptr) != EAS_SUCCESS) return failure("cannot open the live MIDI stream");
    state->block.resize(static_cast<std::size_t>(EAS_Config()->mixBufferSize) * 2);
    state->used = state->block.size() / 2;
    return std::unique_ptr<Synth>{new Synth(std::move(state))};
}

void Synth::send(std::span<const std::uint8_t> message) {
    std::uint8_t bytes[3];
    const std::size_t count = std::min(message.size(), sizeof bytes);
    std::copy_n(message.begin(), count, bytes);
    if (count) EAS_WriteMIDIStream(state_->eas, state_->live, bytes, static_cast<EAS_I32>(count));
}

Result<void> Synth::play(Bytes song, bool repeat) {
    stop();
    state_->track.bytes = std::move(song);
    if (EAS_OpenFile(state_->eas, state_->track.locate(), &state_->song) != EAS_SUCCESS) {
        state_->song = nullptr;
        return failure("not a MIDI file the synthesizer can read");
    }
    if (EAS_Prepare(state_->eas, state_->song) != EAS_SUCCESS) {
        stop();
        return failure("broken MIDI file");
    }
    loop(repeat);
    return {};
}

void Synth::stop() {
    if (!state_->song) return;
    EAS_CloseFile(state_->eas, state_->song);
    state_->song = nullptr;
}

void Synth::loop(bool value) {
    if (state_->song) EAS_SetRepeat(state_->eas, state_->song, value ? -1 : 0);
}

bool Synth::done() const {
    EAS_STATE state = EAS_STATE_STOPPED;
    if (state_->song) EAS_State(state_->eas, state_->song, &state);
    return state == EAS_STATE_STOPPED || state == EAS_STATE_ERROR;
}

void Synth::mix(std::int32_t* stereo, std::size_t frames, float gain) {
    const std::size_t block = state_->block.size() / 2;
    while (frames) {
        if (state_->used == block) {
            EAS_I32 generated = 0;
            if (EAS_Render(state_->eas, state_->block.data(), static_cast<EAS_I32>(block), &generated) != EAS_SUCCESS || generated != static_cast<EAS_I32>(block)) {
                std::fill(state_->block.begin(), state_->block.end(), EAS_PCM{0});
            }
            state_->used = 0;
        }
        const std::size_t count = std::min(frames, block - state_->used);
        for (std::size_t i = 0; i < count * 2; ++i) stereo[i] += static_cast<std::int32_t>(static_cast<float>(state_->block[state_->used * 2 + i]) * gain);
        stereo += count * 2;
        state_->used += count;
        frames -= count;
    }
}

}
