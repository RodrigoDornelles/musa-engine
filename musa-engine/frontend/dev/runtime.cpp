#include "musa-engine/frontend/dev/runtime.hpp"

#include <charconv>
#include <algorithm>
#include <cstring>

#include "musa-engine/backend/graphics/text.hpp"
#include "musa-engine/common/io/files.hpp"
#include "musa-engine/common/io/source.hpp"

#if defined(MUSA_WREN_ARENA)
extern "C" int wrenArenaResize(std::uint32_t bytes);
#endif

namespace musa::game {

namespace {

constexpr double kLoadBudgetMs = 3.0;
constexpr std::uint32_t kMagic = 0x4153554du;
constexpr std::uint32_t kVersion = 3;
constexpr std::size_t kRecentLines = 10;

std::string wrapped(std::string_view text, std::size_t width) {
    std::string out;
    std::size_t column = 0;
    for (const char c : text) {
        const bool continuation = (static_cast<unsigned char>(c) & 0xc0) == 0x80;
        if (!continuation && c != '\n' && column >= width) {
            out += '\n';
            column = 0;
        }
        out += c;
        if (c == '\n') column = 0;
        else if (!continuation) ++column;
    }
    return out;
}

struct Header {
    std::uint32_t magic;
    std::uint32_t version;
    std::uint64_t signature;
    std::uint32_t payload;
    std::uint32_t reserved;
};

struct NativeBlock {
    math::Random::State random;
    PadState previous[kMaxPlayers];
    MouseState previous_mouse;
};

}

struct Runtime::Instance {
    explicit Instance(net::Session& session, std::filesystem::path root, Log log)
        : host{library, scene, session, std::move(root), std::move(log), {}, {}, math::Random{}} {}

    assets::Library library;
    graphics::Scene scene;
    script::Host host;
    std::unique_ptr<script::Vm> vm;
};

Runtime::Runtime(std::filesystem::path root, std::filesystem::path script, net::Session& session, Log log, Options options) : root_{std::move(root)}, script_{std::move(script)}, session_{session}, log_{std::move(log)}, options_{std::move(options)} {
    if (!options_.development) return;
    recent_ = std::make_shared<std::vector<std::string>>();
    log_ = [recent = recent_, forward = std::move(log_)](std::string_view line) {
        if (recent->size() >= kRecentLines) recent->erase(recent->begin());
        recent->emplace_back(line);
        if (forward) forward(line);
    };
}

Runtime::~Runtime() = default;

std::optional<unsigned> Runtime::frameskip() const {
    const auto found = options_.core_options.find("musa-frameskip");
    if (found == options_.core_options.end()) return std::nullopt;
    unsigned value = 0;
    const auto& text = found->second;
    if (std::from_chars(text.data(), text.data() + text.size(), value).ec != std::errc{}) return std::nullopt;
    return std::min(value, 3u);
}

bool Runtime::quit_requested() const { return instance_ && instance_->host.quit_requested; }

Result<std::unique_ptr<Runtime::Instance>> Runtime::build() const {
    std::string text;
    if (options_.scene_module.empty()) {
        auto source = read_text(script_);
        if (!source) return std::unexpected{source.error()};
        text = std::move(*source);
    } else {
        text = "import \"" + options_.scene_module + "\" for " + options_.scene_class + "\nGame.run(" + options_.scene_class + ".new(), \"" + options_.scene_module + ".wren:" + options_.scene_class + "\")\n";
    }
    auto instance = std::make_unique<Instance>(session_, root_, log_);
    instance->scene.width = options_.width;
    instance->scene.height = options_.height;
    instance->host.high_quality = options_.high_quality;
    instance->host.device = options_.device;
    instance->host.core_options = &options_.core_options;
    if (options_.seed) instance->host.random.reseed(*options_.seed);
    instance->host.vm_limit = options_.wren_memory;
    instance->host.audio.route_midi(options_.midi);
    instance->host.audio.route_sounds(options_.sounds);
    instance->host.translations.set_system(options_.language);
    if (instance_) instance->host.translations.force(instance_->host.translations.forced());
    instance->host.loader = std::make_unique<Loader>(options_.workers);
    std::vector<std::uint8_t> soundfont;
    if (!options_.soundfont.empty()) {
        auto bytes = read_file(options_.soundfont);
        if (!bytes) return std::unexpected{bytes.error()};
        soundfont = std::move(*bytes);
    }
    if (auto ok = instance->host.audio.configure(options_.audio_use_fm, std::move(soundfont)); !ok) return std::unexpected{ok.error()};
    if (options_.discover) instance->host.files = DirSource{root_}.list({}, ".wren");
    auto vm = script::Vm::create(instance->host, text);
    if (!vm) {
        const std::string& message = vm.error();
        if (!options_.scene_module.empty()) return failure(script::scene_failure(message, options_.scene_module, options_.scene_class));
        return std::unexpected{message};
    }
    const auto known = [&](const std::filesystem::path& path) {
        const auto wanted = (root_ / path).lexically_normal();
        if (wanted == script_.lexically_normal()) return true;
        for (const auto& module : instance->host.modules) if (module.lexically_normal() == wanted) return true;
        return false;
    };
    for (const auto& file : instance->host.files) {
        if (!known(file) && log_) log_("warning: " + file.generic_string() + " is never imported");
    }
    if (options_.capacity > 0) (*vm)->set_capacity(options_.capacity);
    instance->vm = std::move(*vm);
    return instance;
}

Result<std::unique_ptr<Runtime>> Runtime::open(std::filesystem::path root, std::filesystem::path script, net::Session& session, Log log, Options options) {
    std::unique_ptr<Runtime> runtime{new Runtime(std::move(root), std::move(script), session, std::move(log), std::move(options))};
#if defined(MUSA_WREN_ARENA)
    if (const auto bytes = runtime->options_.wren_memory; bytes && !wrenArenaResize(static_cast<std::uint32_t>(bytes))) {
        return failure("cannot reserve " + std::to_string(bytes / 1024) + " KB for the wren arena");
    }
#endif
    auto instance = runtime->build();
    if (instance) {
        runtime->instance_ = std::move(*instance);
    } else {
        if (!runtime->options_.development) return std::unexpected{instance.error()};
        runtime->instance_ = std::make_unique<Instance>(runtime->session_, runtime->root_, runtime->log_);
        runtime->instance_->scene.width = runtime->options_.width;
        runtime->instance_->scene.height = runtime->options_.height;
        runtime->fault(instance.error());
    }
    runtime->loaded_at_ = runtime->newest_source();
    return runtime;
}

void Runtime::fault(const std::string& message) {
    faulted_ = true;
    error_ = message;
    if (log_) log_("script stopped: " + message);
}

void Runtime::update(const InputFrame& input) {
    if (faulted_) return;
    Instance& i = *instance_;
    i.host.input = input;
    i.host.loader->poll(kLoadBudgetMs);
    if (auto ok = i.vm->update(kFixedStep); !ok) fault(ok.error());
    i.host.previous_input = input;
}

void Runtime::draw() {
    if (faulted_) {
        if (options_.development) draw_error();
        return;
    }
    Instance& i = *instance_;
    i.scene.commands.clear();
    i.scene.recycle();
    i.scene.instances = 0;
    i.scene.impostors = 0;
    if (auto ok = i.vm->draw(); !ok) fault(ok.error());
}

void Runtime::overlay(std::string_view text) {
    if (faulted_) return;
    const int size = std::max(12, instance_->scene.height / 36);
    print(instance_->scene.width / 20 + 2, size + 2, size, text, math::Vec4{0, 0, 0, 1});
    print(instance_->scene.width / 20, size, size, text, math::Vec4{1, 1, 0.4f, 1});
}

void Runtime::draw_error() {
    Instance& i = *instance_;
    i.scene.commands.clear();
    i.scene.recycle();
    i.scene.clear = math::Vec4{0.35f, 0.62f, 0.86f, 1.0f};
    const int size = std::max(12, i.scene.height / 28);
    const int margin = i.scene.width / 12;
    const auto columns = static_cast<std::size_t>(std::max(16, (i.scene.width - 2 * margin) * 2 / size));
    std::string text = "Erro\n\n" + wrapped(error_, columns) + "\n";
    for (const std::string& line : *recent_) {
        if (!line.starts_with("script stopped: ")) text += "\n" + wrapped(line, columns);
    }
    print(margin, margin, size, text, math::Vec4{1, 1, 1, 1});
}

void Runtime::print(int x, int y, int size, std::string_view text, math::Vec4 color) {
    Instance& i = *instance_;
    assets::Fonts& fonts = i.host.fonts;
    assets::FontId id = fonts.find("", size);
    if (!id) {
        const auto bytes = assets::default_font_bytes();
        auto added = fonts.add("", size, {bytes.begin(), bytes.end()}, ".ttf");
        if (!added) return;
        id = *added;
    }
    std::vector<assets::GlyphQuad> quads;
    fonts.layout(i.library, id, text, x, y, quads);
    graphics::append_text(i.scene, quads, color);
}

void Runtime::set_audible(bool audible) { instance_->host.audio.set_audible(audible); }

void Runtime::render_audio(std::span<std::int16_t> stereo) { instance_->host.audio.render(stereo); }

const graphics::Scene& Runtime::scene() const { return instance_->scene; }

const assets::Library& Runtime::library() const { return instance_->library; }

std::size_t Runtime::state_size() const { return sizeof(Header) + sizeof(NativeBlock) + (instance_->vm ? instance_->vm->capacity() : 0); }

Result<void> Runtime::save(std::span<std::uint8_t> out) {
    if (faulted_) return failure("script is stopped");
    Instance& i = *instance_;
    auto blob = i.vm->save();
    if (!blob) return std::unexpected{blob.error()};
    const std::size_t payload = sizeof(NativeBlock) + blob->bytes.size();
    if (sizeof(Header) + payload > out.size() || blob->bytes.size() > i.vm->capacity()) {
        return failure("state needs " + std::to_string(blob->bytes.size()) + " bytes, state-size is " + std::to_string(i.vm->capacity()));
    }
    std::memset(out.data(), 0, out.size());
    const Header header{kMagic, kVersion, blob->signature, static_cast<std::uint32_t>(payload), 0};
    NativeBlock native{};
    native.random = i.host.random.state();
    for (unsigned p = 0; p < kMaxPlayers; ++p) native.previous[p] = i.host.previous_input.pads[p];
    native.previous_mouse = i.host.previous_input.mouse;
    std::memcpy(out.data(), &header, sizeof header);
    std::memcpy(out.data() + sizeof header, &native, sizeof native);
    std::memcpy(out.data() + sizeof header + sizeof native, blob->bytes.data(), blob->bytes.size());
    return {};
}

Result<void> Runtime::load(std::span<const std::uint8_t> in) {
    if (in.size() < sizeof(Header) + sizeof(NativeBlock)) return failure("state is too small");
    Header header;
    std::memcpy(&header, in.data(), sizeof header);
    if (header.magic != kMagic || header.version != kVersion) return failure("not a musa state");
    if (header.payload < sizeof(NativeBlock) || sizeof header + header.payload > in.size()) return failure("state is truncated");
    NativeBlock native;
    std::memcpy(&native, in.data() + sizeof header, sizeof native);
    Instance& i = *instance_;
    if (!i.vm) return failure("script is stopped");
    const auto script_bytes = in.subspan(sizeof header + sizeof native, header.payload - sizeof native);
    if (auto ok = i.vm->load(script_bytes); !ok) return ok;
    i.host.random.set_state(native.random);
    for (unsigned p = 0; p < kMaxPlayers; ++p) i.host.previous_input.pads[p] = native.previous[p];
    i.host.previous_input.mouse = native.previous_mouse;
    faulted_ = false;
    return {};
}

std::filesystem::file_time_type Runtime::newest_source() const {
    std::error_code ignored;
    auto newest = std::filesystem::last_write_time(script_, ignored);
    for (const auto& module : instance_->host.modules) newest = std::max(newest, std::filesystem::last_write_time(module, ignored));
    if (options_.discover) {
        for (const auto& file : DirSource{root_}.list({}, ".wren")) newest = std::max(newest, std::filesystem::last_write_time(root_ / file, ignored));
    }
    return newest;
}

bool Runtime::script_changed() const { return newest_source() != loaded_at_; }

ReloadOutcome Runtime::reload() {
    const auto stamp = newest_source();
    if (stamp == loaded_at_) return ReloadOutcome::Unchanged;
    loaded_at_ = stamp;

    auto fresh = build();
    if (!fresh) {
        if (log_) log_("reload failed, keeping the running script: " + fresh.error());
        return ReloadOutcome::Failed;
    }

    auto before = faulted_ ? Result<script::Blob>{failure("faulted")} : instance_->vm->save();
    ReloadOutcome outcome = ReloadOutcome::FreshState;
    if (before) {
        auto loaded = (*fresh)->vm->load(before->bytes);
        auto after = loaded ? (*fresh)->vm->save() : Result<script::Blob>{failure(loaded.error())};
        if (after && after->signature == before->signature) {
            (*fresh)->host.random.set_state(instance_->host.random.state());
            (*fresh)->host.previous_input = instance_->host.previous_input;
            outcome = ReloadOutcome::KeptState;
        } else {
            if (log_) log_(loaded ? "reload: state layout changed, starting from the new script's state" : "reload: state did not load: " + loaded.error());
            fresh = build();
            if (!fresh) {
                if (log_) log_("reload failed, keeping the running script: " + fresh.error());
                return ReloadOutcome::Failed;
            }
        }
    }
    instance_ = std::move(*fresh);
    loaded_at_ = newest_source();
    faulted_ = false;
    return outcome;
}

Result<void> Runtime::restart() {
    auto fresh = build();
    if (!fresh) return std::unexpected{fresh.error()};
    instance_ = std::move(*fresh);
    faulted_ = false;
    return {};
}

}
