#include <algorithm>
#include <cstdio>
#include <memory>
#include <new>
#include <optional>
#include <string>

#include <kos.h>
#include <dc/sound/sound.h>
#include <malloc.h>

#include "musa-engine/common/input/input.hpp"
#include "musa-engine/core/net/session.hpp"
#include "musa-engine/frontend/dev/manifest.hpp"
#include "musa-engine/frontend/dev/runtime.hpp"
#include "musa-engine/frontend/dev/splash.hpp"
#include "musa-engine/infrastructure/dreamcast/device.hpp"
#include "musa-engine/infrastructure/dreamcast/music.hpp"
#include "musa-engine/infrastructure/dreamcast/sounds.hpp"

KOS_INIT_FLAGS(INIT_DEFAULT);

extern "C" const std::uint8_t musa_romdisk[];
extern "C" const std::uint8_t musa_soundbank[];

namespace {

using namespace musa;

constexpr int kWidth = 640;
constexpr int kHeight = 480;
constexpr int kSampleRate = 44100;
constexpr std::size_t kStack = 512 * 1024;
constexpr std::int64_t kStepMicros = 16667;
constexpr std::int64_t kMaxSteps = 8;
constexpr std::uint64_t kMusicMicros = 8000;

game::Runtime* playing = nullptr;

void show(const std::string& text) {
    std::printf("%s\n", text.c_str());
    vid_clear(0, 0, 0);
    std::size_t line = 0;
    for (std::size_t at = 0; at < text.size() && line < 16; at += 48, ++line) {
        bfont_draw_str(vram_s + (40 + line * 24) * kWidth + 32, kWidth, true, text.substr(at, 48).c_str());
    }
}

void boot_frame(graphics::dreamcast::Device& device) {
    graphics::Scene scene;
    scene.width = kWidth;
    scene.height = kHeight;
    scene.clear = math::Vec4{0.0f, 0.0f, 0.0f, 1.0f};
    game::draw_splash(scene);
    const assets::Library library;
    for (int buffer = 0; buffer < 2; ++buffer) device.render(scene, library, {0, kWidth, kHeight});
}

void report_memory(const char* stage) {
    const struct mallinfo memory = mallinfo();
    std::printf("musa: %s, heap %u KB, vram livre %u KB\n", stage, static_cast<unsigned>(memory.uordblks / 1024), static_cast<unsigned>(pvr_mem_available() / 1024));
}

void out_of_memory() {
    report_memory("sem memoria");
    pvr_shutdown();
    vid_set_mode(DM_640x480, PM_RGB565);
    vid_clear(0, 0, 0);
    const struct mallinfo memory = mallinfo();
    char text[96];
    std::snprintf(text, sizeof text, "musa: sem memoria (heap em %u KB)", static_cast<unsigned>(memory.uordblks / 1024));
    show(text);
    for (;;) thd_sleep(1000);
}

PadState read_pad(int port) {
    PadState pad;
    maple_device_t* device = maple_enum_type(port, MAPLE_FUNC_CONTROLLER);
    if (!device) return pad;
    const auto* state = static_cast<const cont_state_t*>(maple_dev_status(device));
    if (!state) return pad;

    const auto press = [&](bool held, unsigned button) {
        if (held) pad.buttons |= static_cast<std::uint16_t>(1u << button);
    };
    press(state->buttons & CONT_B, 0);
    press(state->buttons & CONT_Y, 1);
    press(state->buttons & CONT_START, 3);
    press(state->buttons & CONT_DPAD_UP, 4);
    press(state->buttons & CONT_DPAD_DOWN, 5);
    press(state->buttons & CONT_DPAD_LEFT, 6);
    press(state->buttons & CONT_DPAD_RIGHT, 7);
    press(state->buttons & CONT_A, 8);
    press(state->buttons & CONT_X, 9);
    press(state->ltrig > 128, 10);
    press(state->rtrig > 128, 11);

    const auto axis = [](int value) {
        return static_cast<std::int16_t>(value > -16 && value < 16 ? 0 : std::clamp(value * 258, -32767, 32767));
    };
    pad.axes[0] = axis(state->joyx);
    pad.axes[1] = axis(state->joyy);
    return pad;
}

void* mix(snd_stream_hnd_t, int requested, int* received) {
    alignas(32) static std::int16_t samples[SND_STREAM_BUFFER_MAX / 2];
    const int bytes = std::min(requested, static_cast<int>(sizeof samples)) & ~3;
    playing->render_audio(std::span<std::int16_t>{samples, static_cast<std::size_t>(bytes / 2)});
    *received = bytes;
    return samples;
}

void* play(void*) {
    std::printf("musa: carregando...\n");
    std::optional<graphics::dreamcast::Device> device;
    device.emplace();
    boot_frame(*device);
    const auto fail = [&](const std::string& message) {
        device.reset();
        vid_set_mode(DM_640x480, PM_RGB565);
        show(message);
    };
    fs_romdisk_mount("/rd", musa_romdisk, 0);

    auto manifest = game::load_manifest("/rd/musa.toml");
    if (!manifest) {
        fail(manifest.error());
        return nullptr;
    }
    if (manifest->development) std::set_new_handler(out_of_memory);
    report_memory("inicio");
    net::OfflineSession session;
    snd_stream_init();
    audio::dreamcast::Music music;
    audio::dreamcast::Sounds sounds;
    const auto bank = music.load(musa_soundbank);
    if (!bank) std::printf("%s\n", bank.error().c_str());
    report_memory("banco de som");
    auto runtime = game::Runtime::open(manifest->root, manifest->script, session, [](std::string_view line) { std::printf("%.*s\n", static_cast<int>(line.size()), line.data()); },
                                       {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity,
                                        .width = kWidth, .height = kHeight, .audio_use_fm = manifest->audio_use_fm, .high_quality = false,
                                        .soundfont = manifest->soundfont, .language = "pt-BR", .development = manifest->development, .device = "dreamcast", .wren_memory = manifest->wren_memory,
                                        .seed = static_cast<std::uint64_t>(rtc_unix_secs()) << 20 ^ timer_us_gettime64(), .midi = bank ? &music : nullptr, .sounds = &sounds, .core_options = manifest->core_options});
    if (!runtime) {
        fail(runtime.error());
        return nullptr;
    }

    report_memory("jogo aberto");
    std::printf("musa: ram de som livre %u KB\n", unsigned(snd_mem_available() / 1024));
    playing = runtime->get();
    const snd_stream_hnd_t stream = snd_stream_alloc(mix, SND_STREAM_BUFFER_MAX);
    snd_stream_start(stream, kSampleRate, 1);

    std::uint64_t last = timer_us_gettime64();
    std::uint64_t window = last;
    unsigned frames = 0;
    char status[160] = "";
    std::uint64_t spent[4] = {};
    unsigned updates = 0;
    const auto timed = [&](int slot, auto&& work) {
        const std::uint64_t from = timer_us_gettime64();
        work();
        spent[slot] += timer_us_gettime64() - from;
    };
    std::uint64_t played = last;
    std::int64_t pending = 0;
    while (!playing->quit_requested()) {
        const std::uint64_t now = timer_us_gettime64();
        pending += static_cast<std::int64_t>(now - last);
        last = now;
        if (now - played >= kMusicMicros) {
            music.update(static_cast<float>(now - played) / 1000000.0f);
            sounds.update(static_cast<float>(now - played) / 1000000.0f);
            played = now;
        }
        const std::int64_t due = (pending + kStepMicros / 2) / kStepMicros;
        if (due < static_cast<std::int64_t>(playing->frameskip().value_or(0)) + 1) {
            timed(3, [&] { snd_stream_poll(stream); });
            thd_sleep(1);
            continue;
        }
        const unsigned steps = static_cast<unsigned>(std::min(due, kMaxSteps));
        pending -= steps * kStepMicros;
        if (pending > kStepMicros) pending = 0;

        InputFrame input;
        for (unsigned port = 0; port < kMaxPlayers; ++port) input.pads[port] = read_pad(static_cast<int>(port));
        for (unsigned step = 0; step < steps; ++step) {
            timed(0, [&] { playing->update(input); });
            timed(3, [&] { snd_stream_poll(stream); });
            ++updates;
        }

        timed(1, [&] { playing->draw(); });
        playing->overlay(status);
        timed(2, [&] { device->render(playing->scene(), playing->library(), {0, kWidth, kHeight}); });
        timed(3, [&] { snd_stream_poll(stream); });
        for (const std::string& error : device->take_errors()) std::printf("%s\n", error.c_str());

        static bool first = true;
        if (first) report_memory("primeiro quadro");
        first = false;
        ++frames;
        if (now - window >= 1000000) {
            const struct mallinfo memory = mallinfo();
            std::snprintf(status, sizeof status, "%.1f fps  %u tris  ram %u KB  vram livre %u KB  notas %u\nms/quadro: update %u (x%u) draw %u render %u audio %u", static_cast<double>(frames) * 1000000.0 / static_cast<double>(now - window),
                          static_cast<unsigned>(device->stats().triangles), static_cast<unsigned>(memory.uordblks / 1024), static_cast<unsigned>(pvr_mem_available() / 1024), music.playing(),
                          static_cast<unsigned>(spent[0] / 1000 / frames), updates / frames, static_cast<unsigned>(spent[1] / 1000 / frames),
                          static_cast<unsigned>(spent[2] / 1000 / frames), static_cast<unsigned>(spent[3] / 1000 / frames));
            std::printf("%s\n", status);
            std::fill(std::begin(spent), std::end(spent), 0);
            updates = 0;
            window = now;
            frames = 0;
        }
    }
    snd_stream_destroy(stream);
    return thd_get_current();
}

}

int main() {
    kthread_attr_t attributes{};
    attributes.stack_size = kStack;
    attributes.label = "musa";
    kthread_t* thread = thd_create_ex(&attributes, play, nullptr);
    void* quit = nullptr;
    thd_join(thread, &quit);
    if (quit) arch_menu();
    for (;;) thd_sleep(1000);
}
