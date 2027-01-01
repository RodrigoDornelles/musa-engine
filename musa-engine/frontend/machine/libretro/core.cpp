#include <chrono>
#include <cstdlib>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "libretro.h"
#include "musa-engine/common/input/mouse.hpp"
#include "musa-engine/frontend/dev/content.hpp"
#include "musa-engine/frontend/dev/manifest.hpp"
#include "musa-engine/frontend/dev/runtime.hpp"
#include "musa-engine/infrastructure/libretro/rooms_session.hpp"
#include "musa-engine/infrastructure/opengl/renderer.hpp"

namespace {

using namespace musa;

constexpr unsigned kDefaultWidth = 640;
constexpr unsigned kDefaultHeight = 480;
constexpr unsigned kReloadPollFrames = 30;
constexpr const char* kCoreName = "Musa Engine";
constexpr const char* kVersion = "0.1.0";
#if defined(__EMSCRIPTEN__)
constexpr const char* kDevice = "browser";
#else
constexpr const char* kDevice = "retroarch";
#endif

retro_environment_t environment = nullptr;
retro_video_refresh_t video_refresh = nullptr;
retro_input_poll_t input_poll = nullptr;
retro_input_state_t input_state = nullptr;
retro_audio_sample_batch_t audio_batch = nullptr;
retro_log_printf_t log_printf = nullptr;
retro_hw_render_callback hardware{};

struct Core {
    game::Content source;

    explicit Core(game::Content opened) : source{std::move(opened)} {}

    std::unique_ptr<libretro::RoomsSession> session;
    std::unique_ptr<game::Runtime> runtime;
    std::unique_ptr<graphics::Renderer> renderer;
    std::string content;
    std::string game_name;
    unsigned frame = 0;
    bool hot_reload = false;
    bool hot_reload_forced = false;
    unsigned width = kDefaultWidth;
    unsigned height = kDefaultHeight;
    bool filter_forced = false;
    bool metrics = false;
    bool metrics_forced = false;
    unsigned frameskip = 0;
    unsigned skipped = 0;
    graphics::Target::Filter filter = graphics::Target::Filter::Bilinear;
    std::size_t state_size = 0;
    MouseTracker mouse;
};

std::unique_ptr<Core> core;

void log(retro_log_level level, const std::string& text) {
    if (log_printf) log_printf(level, "[musa] %s\n", text.c_str());
}

bool wants_high_quality(const std::map<std::string, std::string>& forced) {
    std::string value = "auto";
    retro_variable variable{"musa-quality", nullptr};
    if (const auto found = forced.find("musa-quality"); found != forced.end()) value = found->second;
    else if (environment && environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value) value = variable.value;
    if (value == "low") return false;
    if (value == "high") return true;
#if defined(__arm__)
    return false;
#else
    return true;
#endif
}

void refresh_options() {
    if (!core) return;
    if (!core->hot_reload_forced) {
        retro_variable variable{"musa-hot-reload", nullptr};
        core->hot_reload = environment && environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value && std::strcmp(variable.value, "enabled") == 0;
    }
    if (!core->metrics_forced) {
        retro_variable variable{"musa-metrics", nullptr};
        core->metrics = environment && environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value && std::strcmp(variable.value, "enabled") == 0;
    }
    retro_variable skip{"musa-frameskip", nullptr};
    core->frameskip = environment && environment(RETRO_ENVIRONMENT_GET_VARIABLE, &skip) && skip.value ? static_cast<unsigned>(std::clamp(std::atoi(skip.value), 0, 3)) : 0;
    if (!core->filter_forced) {
        retro_variable variable{"musa-filter", nullptr};
        if (environment && environment(RETRO_ENVIRONMENT_GET_VARIABLE, &variable) && variable.value) {
            core->filter = std::strcmp(variable.value, "nearest") == 0 ? graphics::Target::Filter::Nearest : graphics::Target::Filter::Bilinear;
        }
    }
}

void RETRO_CALLCONV context_reset() {
    if (!core) return;
    auto renderer = graphics::Renderer::create(hardware.get_proc_address);
    if (!renderer) {
        log(RETRO_LOG_ERROR, renderer.error());
        return;
    }
    core->renderer = std::move(*renderer);
}

void RETRO_CALLCONV context_destroy() {
    if (core) core->renderer.reset();
}

bool negotiate_hardware_render() {
    unsigned preferred = RETRO_HW_CONTEXT_NONE;
    if (!environment(RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER, &preferred) ||
        (preferred != RETRO_HW_CONTEXT_OPENGL && preferred != RETRO_HW_CONTEXT_OPENGLES2)) {
        preferred = RETRO_HW_CONTEXT_OPENGLES2;
    }
    hardware = {};
    hardware.context_type = static_cast<retro_hw_context_type>(preferred);
    hardware.context_reset = context_reset;
    hardware.context_destroy = context_destroy;
    hardware.depth = true;
    hardware.bottom_left_origin = true;
    if (environment(RETRO_ENVIRONMENT_SET_HW_RENDER, &hardware)) return true;
    hardware.context_type = preferred == RETRO_HW_CONTEXT_OPENGLES2 ? RETRO_HW_CONTEXT_OPENGL : RETRO_HW_CONTEXT_OPENGLES2;
    return environment(RETRO_ENVIRONMENT_SET_HW_RENDER, &hardware);
}

PadState read_pad(unsigned port) {
    PadState pad;
    for (unsigned button = 0; button < kButtonCount; ++button) {
        if (input_state(port, RETRO_DEVICE_JOYPAD, 0, button)) pad.buttons |= static_cast<std::uint16_t>(1u << button);
    }
    pad.axes[0] = input_state(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X);
    pad.axes[1] = input_state(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y);
    pad.axes[2] = input_state(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X);
    pad.axes[3] = input_state(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y);
    for (auto& axis : pad.axes) {
        if (axis > -4000 && axis < 4000) axis = 0;
    }
    return pad;
}

MouseSample read_mouse() {
    const auto relative = [](unsigned id) { return input_state(0, RETRO_DEVICE_MOUSE, 0, id); };
    const auto pointer = [](unsigned id) { return input_state(0, RETRO_DEVICE_POINTER, 0, id); };
    return {
        .delta_x = relative(RETRO_DEVICE_ID_MOUSE_X),
        .delta_y = relative(RETRO_DEVICE_ID_MOUSE_Y),
        .pointer_x = pointer(RETRO_DEVICE_ID_POINTER_X),
        .pointer_y = pointer(RETRO_DEVICE_ID_POINTER_Y),
        .touch = pointer(RETRO_DEVICE_ID_POINTER_PRESSED) != 0,
        .left = relative(RETRO_DEVICE_ID_MOUSE_LEFT) != 0,
        .right = relative(RETRO_DEVICE_ID_MOUSE_RIGHT) != 0,
        .wheel_up = relative(RETRO_DEVICE_ID_MOUSE_WHEELUP) != 0,
        .wheel_down = relative(RETRO_DEVICE_ID_MOUSE_WHEELDOWN) != 0,
    };
}

InputFrame read_input() {
    InputFrame input;
    for (unsigned port = 0; port < kMaxPlayers; ++port) input.pads[port] = read_pad(port);
    input.mouse = core->mouse.apply(read_mouse(), static_cast<int>(core->width), static_cast<int>(core->height));
    return input;
}

const char* system_language() {
    static constexpr const char* kCodes[] = {"en", "ja", "fr", "es", "de", "it", "nl", "pt-BR", "pt-PT", "ru", "ko", "zh-TW", "zh-CN", "eo", "pl", "vi", "ar", "el", "tr", "sk", "fa", "he", "ast", "fi", "id", "sv", "uk", "cs", "ca-valencia", "ca", "en-GB", "hu", "be", "gl", "nb", "ga", "th"};
    unsigned language = RETRO_LANGUAGE_ENGLISH;
    if (!environment(RETRO_ENVIRONMENT_GET_LANGUAGE, &language) || language >= std::size(kCodes)) return kCodes[0];
    return kCodes[language];
}

std::filesystem::path scratch_dir() {
    const char* saves = nullptr;
    if (environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &saves) && saves && *saves) return std::filesystem::path{saves} / ".musa-content";
    std::error_code error;
    auto temp = std::filesystem::temp_directory_path(error);
    return (error ? std::filesystem::path{"."} : temp) / "musa-content";
}

bool output_enabled(int bit) {
    int flags = 3;
    environment(RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE, &flags);
    return (flags & bit) != 0;
}

constexpr int kVideoOutput = 1, kAudioOutput = 2;
constexpr unsigned kResyncSteps = 3;
constexpr std::size_t kAudioFrames = audio::kSampleRate / 60;

std::size_t audio_frames_for(double wall, double blocked) {
    constexpr double kChunk = static_cast<double>(kAudioFrames);
    constexpr double kThreshold = kChunk * 0.6;
    constexpr double kStall = 0.25;
    constexpr double kFull = 0.004;
    static double owed = 0.0;
    if (wall > kStall || blocked > kFull) owed = 0.0;
    else owed = std::clamp(owed + wall * audio::kSampleRate - kChunk, -kChunk, kChunk * 3.0);
    if (owed < kThreshold) return kAudioFrames;
    const double extra = std::min(owed, kChunk);
    owed -= extra;
    return kAudioFrames + static_cast<std::size_t>(extra);
}

}

extern "C" {

RETRO_API unsigned retro_api_version() { return RETRO_API_VERSION; }

RETRO_API void retro_set_environment(retro_environment_t callback) {
    environment = callback;
    static const retro_variable variables[] = {{"musa-hot-reload", "Hot reload the game script; disabled|enabled"}, {"musa-filter", "Scaling filter; bilinear|nearest"}, {"musa-metrics", "Show frame metrics; disabled|enabled"}, {"musa-quality", "Graphics quality (on load); auto|low|high"}, {"musa-frameskip", "Skipped frames between draws; 0|1|2|3"}, {nullptr, nullptr}};
    environment(RETRO_ENVIRONMENT_SET_VARIABLES, const_cast<retro_variable*>(variables));
    bool no_content = false;
    environment(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &no_content);
    retro_log_callback logging{};
    if (environment(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging)) log_printf = logging.log;
    libretro::RoomsSession::register_packets(callback);
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t callback) { video_refresh = callback; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t) {}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t callback) { audio_batch = callback; }
RETRO_API void retro_set_input_poll(retro_input_poll_t callback) { input_poll = callback; }
RETRO_API void retro_set_input_state(retro_input_state_t callback) { input_state = callback; }

RETRO_API void retro_init() {}
RETRO_API void retro_deinit() { core.reset(); }

RETRO_API void retro_get_system_info(retro_system_info* info) {
    std::memset(info, 0, sizeof *info);
    info->library_name = kCoreName;
    info->library_version = kVersion;
    info->valid_extensions = "toml|wren|zip|txt";
    info->need_fullpath = true;
    info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(retro_system_av_info* info) {
    std::memset(info, 0, sizeof *info);
    const unsigned width = core ? core->width : kDefaultWidth;
    const unsigned height = core ? core->height : kDefaultHeight;
    info->geometry.base_width = width;
    info->geometry.base_height = height;
    info->geometry.max_width = width;
    info->geometry.max_height = height;
    info->geometry.aspect_ratio = static_cast<float>(width) / static_cast<float>(height);
    info->timing.fps = 60.0;
    info->timing.sample_rate = audio::kSampleRate;
}

RETRO_API void retro_set_controller_port_device(unsigned, unsigned) {}

RETRO_API bool retro_load_game(const retro_game_info* game) {
    if (!game || !game->path) {
        log(RETRO_LOG_ERROR, "no game script given");
        return false;
    }
    auto source = game::open_content(game->path, scratch_dir());
    if (!source) {
        log(RETRO_LOG_ERROR, source.error());
        return false;
    }
    auto manifest = game::load_manifest(source->entry());
    if (!manifest) {
        log(RETRO_LOG_ERROR, manifest.error());
        return false;
    }
    log(RETRO_LOG_WARN, "musa: listing game files is unavailable in the libretro core; scenes are resolved from musa.toml only");
    retro_pixel_format format = manifest->color == "16bpp" ? RETRO_PIXEL_FORMAT_RGB565 : RETRO_PIXEL_FORMAT_XRGB8888;
    environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format);
    if (!negotiate_hardware_render()) {
        log(RETRO_LOG_ERROR, "the frontend offers no OpenGL or OpenGL ES context");
        return false;
    }

    auto fresh = std::make_unique<Core>(std::move(*source));
    fresh->content = game->path;
    fresh->game_name = manifest->name;
    fresh->width = manifest->width;
    fresh->height = manifest->height;
    fresh->filter_forced = manifest->core_options.contains("musa-filter");
    fresh->filter = manifest->filter == "nearest" ? graphics::Target::Filter::Nearest : graphics::Target::Filter::Bilinear;
    fresh->metrics_forced = manifest->core_options.contains("musa-metrics");
    fresh->metrics = fresh->metrics_forced && manifest->core_options.at("musa-metrics") == "enabled";
    fresh->hot_reload = manifest->hot_reload;
    fresh->hot_reload_forced = manifest->core_options.contains("musa-hot-reload");
    fresh->session = std::make_unique<libretro::RoomsSession>(environment, fresh->game_name);
    const bool high_quality = wants_high_quality(manifest->core_options);
    auto runtime = game::Runtime::open(manifest->root, manifest->script, *fresh->session, [](std::string_view line) { log(RETRO_LOG_INFO, std::string{line}); }, {.workers = manifest->workers, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity, .width = static_cast<int>(manifest->width), .height = static_cast<int>(manifest->height), .audio_use_fm = manifest->audio_use_fm, .high_quality = high_quality, .soundfont = manifest->soundfont, .language = system_language(),  .development = manifest->development, .device = kDevice, .wren_memory = manifest->wren_memory, .core_options = manifest->core_options});
    if (!runtime) {
        log(RETRO_LOG_ERROR, runtime.error());
        return false;
    }
    fresh->runtime = std::move(*runtime);
    fresh->state_size = fresh->runtime->state_size();
    core = std::move(fresh);
    refresh_options();
    return true;
}

RETRO_API bool retro_load_game_special(unsigned, const retro_game_info*, size_t) { return false; }

RETRO_API void retro_unload_game() { core.reset(); }

RETRO_API void retro_reset() {
    if (!core) return;
    if (auto ok = core->runtime->restart(); !ok) log(RETRO_LOG_ERROR, ok.error());
    core->frame = 0;
}

namespace {

using Clock = std::chrono::steady_clock;

bool perf_enabled() {
    static const char* value = std::getenv("MUSA_PERF");
    return value && *value && *value != '0';
}

struct Perf {
    static constexpr unsigned kWindow = 300;
    Clock::time_point window_start = Clock::now();
    double update = 0, script_draw = 0, gl = 0;
    unsigned frames = 0;

    static double ms(Clock::time_point from, Clock::time_point to) { return std::chrono::duration<double, std::milli>(to - from).count(); }

    struct Frame {
        std::size_t commands;
        std::uint64_t triangles, static_vertices, streamed_vertices, streamed_bytes;
        unsigned trees, impostors;
    };

    void report(const Frame& f) {
        if (!perf_enabled() || ++frames < kWindow) return;
        const auto now = Clock::now();
        const double wall = ms(window_start, now);
        char text[320];
        std::snprintf(text, sizeof text, "perf: %.1f fps, per frame update %.2f ms, script draw %.2f ms, gl submit %.2f ms, %zu draw commands, %llu triangles, %llu static vertices, %llu streamed vertices, %llu streamed KB, %u trees 3d, %u trees 2d", frames * 1000.0 / wall,
                      update / frames, script_draw / frames, gl / frames, f.commands, static_cast<unsigned long long>(f.triangles), static_cast<unsigned long long>(f.static_vertices),
                      static_cast<unsigned long long>(f.streamed_vertices), static_cast<unsigned long long>(f.streamed_bytes / 1024), f.trees - f.impostors, f.impostors);
        log(RETRO_LOG_INFO, text);
        window_start = now;
        update = script_draw = gl = 0;
        frames = 0;
    }
};

Perf perf;

struct Metrics {
    static constexpr double kStutterMs = 30.0;
    Clock::time_point previous{}, window_start{};
    double update = 0, audio = 0, draw = 0, gl = 0;
    double worst = 0;
    unsigned frames = 0, stutters = 0;
    char text[192] = "measuring";

    void begin(Clock::time_point now) {
        if (previous == Clock::time_point{}) previous = window_start = now;
        const double gap = Perf::ms(previous, now);
        previous = now;
        if (gap > kStutterMs) {
            ++stutters;
            char line[192];
            std::snprintf(line, sizeof line, "stutter: frame %.1f ms (update %.1f, audio %.1f, draw %.1f, gl %.1f, outside %.1f)", gap, update, audio, draw, gl, gap - update - audio - draw - gl);
            log(RETRO_LOG_INFO, line);
        }
        worst = std::max(worst, gap);
        ++frames;
        const double wall = Perf::ms(window_start, now);
        if (wall >= 1000.0) {
            std::snprintf(text, sizeof text, "%.0f fps  worst %.0f ms  stutters %u\nupdate %.1f  audio %.1f  draw %.1f  gl %.1f", frames * 1000.0 / wall, worst, stutters, update, audio, draw, gl);
            window_start = now;
            worst = 0;
            frames = 0;
        }
        update = audio = draw = gl = 0;
    }
};

Metrics metrics;

}

static long shot_counter = 0;

RETRO_API void retro_run() {
    if (!core) return;
    ++shot_counter;
    bool options_changed = false;
    if (environment(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &options_changed) && options_changed) refresh_options();

    const auto t0 = Clock::now();
    if (core->metrics) metrics.begin(t0);
    input_poll();
    core->session->update(1.0f / 60.0f);
    static Clock::time_point last_run = t0;
    const double wall = Perf::ms(last_run, t0) / 1000.0;
    last_run = t0;
    unsigned steps = 1;
    if (core->session->player_count() <= 1 && wall > 1.5 / 60.0) steps = static_cast<unsigned>(std::min(wall * 60.0 + 0.5, 4.0));
    auto input = read_input();
    const bool audible = output_enabled(kAudioOutput);
    core->runtime->set_audible(audible);
    for (unsigned step = 0; step < steps; ++step) {
        core->runtime->update(input);
        input.mouse.moved = false;
        input.mouse.wheel = 0;
    }
    if (core->runtime->quit_requested()) environment(RETRO_ENVIRONMENT_SHUTDOWN, nullptr);
    metrics.update = Perf::ms(t0, Clock::now());
    perf.update += metrics.update;

    if (core->hot_reload && ++core->frame % kReloadPollFrames == 0 && core->runtime->script_changed()) {
        switch (core->runtime->reload()) {
            case game::ReloadOutcome::KeptState: log(RETRO_LOG_INFO, "reloaded, state kept"); break;
            case game::ReloadOutcome::FreshState: log(RETRO_LOG_INFO, "reloaded, state restarted"); break;
            default: break;
        }
    }

    if (audible && audio_batch) {
        static std::int16_t samples[kAudioFrames * 4];
        static double blocked = 0.0;
        const std::size_t frames = audio_frames_for(wall, blocked);
        const auto before = Clock::now();
        core->runtime->render_audio(std::span<std::int16_t>{samples, frames * 2});
        metrics.audio = Perf::ms(before, Clock::now());
        const auto sent = Clock::now();
        audio_batch(samples, frames);
        blocked = Perf::ms(sent, Clock::now()) / 1000.0;
    }

    if (!output_enabled(kVideoOutput)) return;
    if (core->skipped < core->runtime->frameskip().value_or(core->frameskip)) {
        ++core->skipped;
        video_refresh(nullptr, core->width, core->height, 0);
        return;
    }
    core->skipped = 0;
    static bool resynced = false;
    resynced = steps >= kResyncSteps && !resynced;
    if (resynced) {
        video_refresh(nullptr, core->width, core->height, 0);
        return;
    }
    const auto t1 = Clock::now();
    core->runtime->draw();
    if (core->metrics) core->runtime->overlay(metrics.text);
    const auto t2 = Clock::now();
    metrics.draw = Perf::ms(t1, t2);
    perf.script_draw += metrics.draw;
    if (core->renderer) {
        core->renderer->render(core->runtime->scene(), core->runtime->library(), {static_cast<unsigned>(hardware.get_current_framebuffer()), static_cast<int>(core->width), static_cast<int>(core->height), core->filter});
        for (const std::string& error : core->renderer->take_errors()) log(RETRO_LOG_ERROR, error);
        static bool format_logged = false;
        if (!format_logged && perf_enabled() && !core->renderer->framebuffer_format().empty()) {
            log(RETRO_LOG_INFO, core->renderer->framebuffer_format());
            format_logged = true;
        }
        static const char* shot_path = std::getenv("MUSA_SHOT");
        static const long shot_frame = std::getenv("MUSA_SHOT_FRAME") ? std::atol(std::getenv("MUSA_SHOT_FRAME")) : 600;
        static bool shot_taken = false;
        if (shot_path && !shot_taken && shot_counter >= shot_frame) {
            shot_taken = true;
            const bool saved = core->renderer->capture_ppm(shot_path, static_cast<int>(core->width), static_cast<int>(core->height));
            log(RETRO_LOG_INFO, saved ? "framebuffer captured" : "framebuffer capture failed");
        }
        video_refresh(RETRO_HW_FRAME_BUFFER_VALID, core->width, core->height, 0);
        metrics.gl = Perf::ms(t2, Clock::now());
        perf.gl += metrics.gl;
        const graphics::Scene& scene = core->runtime->scene();
        const graphics::Renderer& r = *core->renderer;
        perf.report({scene.commands.size(), r.stats().triangles, r.stats().static_vertices, r.stats().streamed_vertices, r.stats().streamed_bytes, scene.instances, scene.impostors});
    } else {
        video_refresh(nullptr, core->width, core->height, 0);
    }
}

RETRO_API size_t retro_serialize_size() { return core ? core->state_size : 0; }

RETRO_API bool retro_serialize(void* data, size_t size) {
    if (!core) return false;
    auto ok = core->runtime->save({static_cast<std::uint8_t*>(data), size});
    if (!ok) log(RETRO_LOG_ERROR, ok.error());
    return ok.has_value();
}

RETRO_API bool retro_unserialize(const void* data, size_t size) {
    if (!core) return false;
    auto ok = core->runtime->load({static_cast<const std::uint8_t*>(data), size});
    if (!ok) log(RETRO_LOG_ERROR, ok.error());
    return ok.has_value();
}

RETRO_API void retro_cheat_reset() {}
RETRO_API void retro_cheat_set(unsigned, bool, const char*) {}
RETRO_API unsigned retro_get_region() { return RETRO_REGION_NTSC; }
RETRO_API void* retro_get_memory_data(unsigned) { return nullptr; }
RETRO_API size_t retro_get_memory_size(unsigned) { return 0; }

}
