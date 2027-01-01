#pragma once

#include <optional>
#include <map>
#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>

#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/common/input/input.hpp"
#include "musa-engine/core/net/session.hpp"
#include "musa-engine/backend/graphics/scene.hpp"
#include "musa-engine/frontend/dev/script/vm.hpp"

namespace musa::game {

inline constexpr double kFixedStep = 1.0 / 60.0;

enum class ReloadOutcome : std::uint8_t { Unchanged, Failed, FreshState, KeptState };

class Runtime {
public:
    using Log = std::function<void(std::string_view)>;

    struct Options {
        unsigned workers = 2;
        std::string scene_module;
        std::string scene_class;
        bool discover = false;
        std::size_t capacity = 0;
        int width = 640;
        int height = 480;
        bool audio_use_fm = false;
        bool high_quality = true;
        std::filesystem::path soundfont{};
        std::string language = "en";
        bool development = false;
        std::string device = "desktop";
        std::size_t wren_memory = 0;
        std::optional<std::uint64_t> seed{};
        audio::MidiSink* midi = nullptr;
        audio::SoundSink* sounds = nullptr;
        std::map<std::string, std::string> core_options{};
    };

    static Result<std::unique_ptr<Runtime>> open(std::filesystem::path root, std::filesystem::path script, net::Session& session, Log log, Options options);
    ~Runtime();

    void update(const InputFrame& input);
    void draw();
    void overlay(std::string_view text);

    void set_audible(bool audible);
    void render_audio(std::span<std::int16_t> stereo);
    const graphics::Scene& scene() const;
    const assets::Library& library() const;
    bool faulted() const { return faulted_; }
    bool quit_requested() const;
    std::optional<unsigned> frameskip() const;

    std::size_t state_size() const;
    Result<void> save(std::span<std::uint8_t> out);
    Result<void> load(std::span<const std::uint8_t> in);

    bool script_changed() const;
    ReloadOutcome reload();
    Result<void> restart();

private:
    struct Instance;

    Runtime(std::filesystem::path root, std::filesystem::path script, net::Session& session, Log log, Options options);
    Result<std::unique_ptr<Instance>> build() const;
    void fault(const std::string& message);
    void draw_error();
    void print(int x, int y, int size, std::string_view text, math::Vec4 color);
    std::filesystem::file_time_type newest_source() const;

    std::filesystem::path root_;
    std::filesystem::path script_;
    net::Session& session_;
    Log log_;
    std::unique_ptr<Instance> instance_;
    std::filesystem::file_time_type loaded_at_;
    bool faulted_ = false;
    mutable Options options_;
    std::shared_ptr<std::vector<std::string>> recent_;
    std::string error_;
};

}
