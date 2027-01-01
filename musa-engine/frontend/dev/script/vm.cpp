#include "musa-engine/frontend/dev/script/vm.hpp"

#include <cstdlib>
#include <cstring>

#include "musa-engine/common/io/files.hpp"

#include "bindings/bindings.hpp"
#include "wren.hpp"

namespace musa::script {

namespace {

constexpr int kSlots = 64;
constexpr const char* kEngineModule = "musa";
constexpr const char* kEngineImports =
    "import \"musa\" for Math, Vec2, Vec3, Vec4, Random, Rng, Engine, Button, Axis, MouseButton, Input, I18n, Multiplayer, PixelFormat, Texture, Model, Voxels, Actor, Draw, Camera, Game, Scatter, Collision, Layer, Hit, Shader, Wind, Particles, Grass, Terrain, Sun, Load, Scheduler, Task, Scene, World, Font, Screen, Audio, Physics, Canvas, Musa\n";
constexpr int kMaxDepth = 40;

#if !defined(MUSA_WREN_ARENA)
void* counted_reallocate(void* memory, std::size_t size, void* user) {
    constexpr std::size_t kHeader = alignof(std::max_align_t);
    Host& host = static_cast<Vm*>(user)->host();
    auto* block = memory ? static_cast<unsigned char*>(memory) - kHeader : nullptr;
    const std::size_t before = block ? *reinterpret_cast<std::size_t*>(block) : 0;
    if (!size) {
        host.vm_used -= before;
        std::free(block);
        return nullptr;
    }
    auto* grown = static_cast<unsigned char*>(std::realloc(block, size + kHeader));
    if (!grown) return nullptr;
    *reinterpret_cast<std::size_t*>(grown) = size;
    host.vm_used += size - before;
    return grown + kHeader;
}
#endif

Vm& self(WrenVM* vm) { return *static_cast<Vm*>(wrenGetUserData(vm)); }

void on_write(WrenVM* vm, const char* text) {
    Host& host = self(vm).host();
    if (!host.log) return;
    std::string_view line{text};
    while (!line.empty() && line.back() == '\n') line.remove_suffix(1);
    if (!line.empty()) host.log(line);
}

void on_error(WrenVM* vm, WrenErrorType type, const char* module, int line, const char* message) {
    if (module && std::strcmp(module, kEngineModule) != 0 && line > 0) --line;
    std::string text;
    if (type == WREN_ERROR_STACK_TRACE) text = "    at " + std::string{module ? module : "?"} + ":" + std::to_string(line) + " " + message;
    else text = std::string{module ? module : "?"} + ":" + std::to_string(line) + ": " + message;
    Vm& vm_self = self(vm);
    if (type != WREN_ERROR_STACK_TRACE) vm_self.error(text);
    if (vm_self.host().log) vm_self.host().log(text);
}

bool is_ident_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool is_ident(char c) { return is_ident_start(c) || (c >= '0' && c <= '9'); }

void scan_setups(Host& host, const std::string& module, const std::string& text) {
    const std::size_t size = text.size();
    std::size_t i = 0;
    std::string current;
    auto skip_space = [&](std::size_t& at) {
        while (at < size) {
            if (text[at] == ' ' || text[at] == '\t' || text[at] == '\r' || text[at] == '\n') ++at;
            else if (text.compare(at, 2, "//") == 0) {
                while (at < size && text[at] != '\n') ++at;
            } else if (text.compare(at, 2, "/*") == 0) {
                int depth = 1;
                at += 2;
                while (at < size && depth > 0) {
                    if (text.compare(at, 2, "/*") == 0) { ++depth; at += 2; }
                    else if (text.compare(at, 2, "*/") == 0) { --depth; at += 2; }
                    else ++at;
                }
            } else break;
        }
    };
    auto word = [&](std::size_t& at) {
        const std::size_t begin = at;
        while (at < size && is_ident(text[at])) ++at;
        return text.substr(begin, at - begin);
    };
    while (i < size) {
        skip_space(i);
        if (i >= size) break;
        const char c = text[i];
        if (c == '"') {
            if (text.compare(i, 3, "\"\"\"") == 0) {
                const std::size_t end = text.find("\"\"\"", i + 3);
                i = end == std::string::npos ? size : end + 3;
                continue;
            }
            ++i;
            while (i < size && text[i] != '"') i += text[i] == '\\' ? 2 : 1;
            ++i;
            continue;
        }
        if (!is_ident_start(c)) { ++i; continue; }
        const std::string token = word(i);
        if (token == "class") {
            skip_space(i);
            if (i < size && is_ident_start(text[i])) current = word(i);
        } else if (token == "static") {
            std::size_t at = i;
            skip_space(at);
            if (at >= size || !is_ident_start(text[at])) continue;
            if (word(at) != "setup") continue;
            skip_space(at);
            if (at >= size || text[at] != '(') continue;
            ++at;
            skip_space(at);
            if (at >= size || text[at] != ')') continue;
            if (current.empty()) continue;
            bool known = false;
            for (const SetupEntry& entry : host.pending_setups) known = known || (entry.module == module && entry.class_name == current);
            if (!known) host.pending_setups.push_back({module, current});
            i = at + 1;
        }
    }
}

WrenLoadModuleResult on_load_module(WrenVM* vm, const char* name) {
    WrenLoadModuleResult result{};
    Host& host = self(vm).host();
    const std::filesystem::path relative = std::filesystem::path{name}.replace_extension(".wren");
    if (relative.is_absolute()) return result;
    for (const auto& part : relative) {
        if (part == "..") return result;
    }
    const std::filesystem::path path = host.root / relative;
    auto text = read_text(path);
    if (!text) return result;
    host.modules.push_back(path);
    std::string source = std::string{kEngineImports} + *text;
    if (std::strcmp(name, kEngineModule) != 0 && std::string_view{name}.find_first_of("\"\\") == std::string_view::npos) {
        scan_setups(host, name, *text);
        source += "\nEngine.moduleDone_(\"" + std::string{name} + "\")\n";
    }
    char* copy = static_cast<char*>(std::malloc(source.size() + 1));
    std::memcpy(copy, source.c_str(), source.size() + 1);
    result.source = copy;
    result.onComplete = [](WrenVM*, const char*, WrenLoadModuleResult done) { std::free(const_cast<char*>(done.source)); };
    return result;
}

}

Vm::Vm(Host& host) : host_{host} {}

Vm::~Vm() {
    if (!vm_) return;
    for (WrenHandle* handle : {game_class_, start_, update_, draw_, save_, load_, ready_, take_, leave_, spec_, spec_of_, prepare_}) {
        if (handle) wrenReleaseHandle(vm_, handle);
    }
    for (WrenHandle* handle : vec_classes_) {
        if (handle) wrenReleaseHandle(vm_, handle);
    }
    wrenFreeVM(vm_);
}

Result<std::unique_ptr<Vm>> Vm::create(Host& host, std::string_view game_source) {
    host.setups.clear();
    host.pending_setups.clear();
    std::unique_ptr<Vm> vm{new Vm(host)};
    WrenConfiguration config;
    wrenInitConfiguration(&config);
    config.writeFn = on_write;
    config.errorFn = on_error;
    config.bindForeignMethodFn = bind_method;
    config.bindForeignClassFn = bind_class;
    config.loadModuleFn = on_load_module;
    config.initialHeapSize = 2u << 20;
    config.minHeapSize = 512u << 10;
    config.userData = vm.get();
#if !defined(MUSA_WREN_ARENA)
    config.reallocateFn = counted_reallocate;
#endif
    vm->vm_ = wrenNewVM(&config);

    if (auto ok = vm->interpret(kEngineModule, engine_source()); !ok) return failure("musa.wren: " + ok.error());
    scan_setups(host, "main", std::string{game_source});
    if (auto ok = vm->interpret("main", std::string{kEngineImports} + std::string{game_source} + "\nEngine.moduleDone_(\"main\")\n"); !ok) return std::unexpected{ok.error()};

    WrenVM* w = vm->vm_;
    wrenEnsureSlots(w, 1);
    wrenGetVariable(w, kEngineModule, "Game", 0);
    vm->game_class_ = wrenGetSlotHandle(w, 0);
    vm->update_ = wrenMakeCallHandle(w, "update_(_)");
    vm->draw_ = wrenMakeCallHandle(w, "draw_()");
    vm->save_ = wrenMakeCallHandle(w, "save_()");
    vm->load_ = wrenMakeCallHandle(w, "load_(_)");
    vm->ready_ = wrenMakeCallHandle(w, "ready_");
    vm->start_ = wrenMakeCallHandle(w, "start_()");
    vm->take_ = wrenMakeCallHandle(w, "take_");
    vm->leave_ = wrenMakeCallHandle(w, "leave_()");
    vm->spec_ = wrenMakeCallHandle(w, "spec_");
    vm->spec_of_ = wrenMakeCallHandle(w, "specOf_(_)");
    vm->prepare_ = wrenMakeCallHandle(w, "prepare_(_)");

    wrenEnsureSlots(w, 1);
    wrenSetSlotHandle(w, 0, vm->game_class_);
    if (auto ok = vm->call(vm->ready_); !ok) return std::unexpected{ok.error()};
    if (!wrenGetSlotBool(w, 0)) return failure("the script never called Game.run(...)");

    if (auto ok = vm->run_setups(); !ok) return std::unexpected{ok.error()};

    wrenSetSlotHandle(w, 0, vm->game_class_);
    if (auto ok = vm->call(vm->start_); !ok) return std::unexpected{ok.error()};
    if (auto ok = vm->apply_transitions(); !ok) return std::unexpected{ok.error()};

    return vm;
}

Result<void> Vm::interpret(const char* module, std::string_view source) {
    last_error_.clear();
    const std::string text{source};
    if (wrenInterpret(vm_, module, text.c_str()) != WREN_RESULT_SUCCESS) return failure(last_error_.empty() ? "script error" : last_error_);
    return {};
}

Result<void> Vm::call(WrenHandle* method) {
    last_error_.clear();
    if (wrenCall(vm_, method) != WREN_RESULT_SUCCESS) return failure(last_error_.empty() ? "script error" : last_error_);
    return {};
}

Result<void> Vm::update(double dt) {
    wrenEnsureSlots(vm_, 2);
    wrenSetSlotHandle(vm_, 0, game_class_);
    wrenSetSlotDouble(vm_, 1, dt);
    if (auto ok = call(update_); !ok) return ok;
    return apply_transitions();
}

WrenHandle* Vm::vec_class(int lanes) {
    static constexpr const char* kNames[] = {"Vec2", "Vec3", "Vec4"};
    WrenHandle*& handle = vec_classes_[lanes - 2];
    if (!handle) {
        wrenEnsureSlots(vm_, 1);
        const int slots = wrenGetSlotCount(vm_);
        wrenEnsureSlots(vm_, slots + 1);
        wrenGetVariable(vm_, kEngineModule, kNames[lanes - 2], slots);
        handle = wrenGetSlotHandle(vm_, slots);
    }
    return handle;
}

Result<void> Vm::run_setups() {
    WrenHandle* setup_call = wrenMakeCallHandle(vm_, "setup()");
    while (setups_run_ < host_.setups.size()) {
        const SetupEntry entry = host_.setups[setups_run_++];
        wrenEnsureSlots(vm_, 1);
        wrenGetVariable(vm_, entry.module.c_str(), entry.class_name.c_str(), 0);
        if (auto ok = call(setup_call); !ok) {
            wrenReleaseHandle(vm_, setup_call);
            return failure(entry.module + "." + entry.class_name + ".setup(): " + ok.error());
        }
    }
    wrenReleaseHandle(vm_, setup_call);
    return {};
}

Result<void> Vm::transition(const std::string& spec, bool leave) {
    const std::size_t colon = spec.rfind(':');
    std::string module = colon == std::string::npos ? std::string{} : spec.substr(0, colon);
    const std::string name = colon == std::string::npos ? std::string{} : spec.substr(colon + 1);
    if (module.size() > 5 && module.compare(module.size() - 5, 5, ".wren") == 0) module.resize(module.size() - 5);
    bool valid = !module.empty() && !name.empty() && is_ident_start(name[0]) && module.find_first_of("\"\\\n\r") == std::string::npos;
    for (const char c : name) valid = valid && is_ident(c);
    if (!valid) return failure("bad scene spec '" + spec + "', expected path/module.wren:ClassName");
    if (leave) {
        wrenEnsureSlots(vm_, 1);
        wrenSetSlotHandle(vm_, 0, game_class_);
        if (auto ok = call(leave_); !ok) return failure("leave(): " + ok.error());
    }
    host_.physics.clear();
    host_.physics_generations.clear();
    ++host_.physics_epoch;
    const std::string unit = "__scene_" + std::to_string(++scenes_);
    const std::string text = std::string{kEngineImports} + "import \"" + module + "\" for " + name + "\nGame.run(" + name + ".new(), \"" + module + ".wren:" + name + "\")\n";
    if (auto ok = interpret(unit.c_str(), text); !ok) return failure(scene_failure(ok.error(), module, name));
    if (auto ok = run_setups(); !ok) return ok;
    wrenEnsureSlots(vm_, 1);
    wrenSetSlotHandle(vm_, 0, game_class_);
    return call(start_);
}

Result<void> Vm::apply_transitions() {
    for (int round = 0; round < 16; ++round) {
        wrenEnsureSlots(vm_, 1);
        wrenSetSlotHandle(vm_, 0, game_class_);
        if (auto ok = call(take_); !ok) return ok;
        if (wrenGetSlotType(vm_, 0) != WREN_TYPE_STRING) return {};
        const std::string spec = wrenGetSlotString(vm_, 0);
        if (auto ok = transition(spec, true); !ok) return ok;
    }
    return failure("scene transitions never settle (goTo in setup, 16 times in a row)");
}

Result<void> Vm::draw() {
    wrenEnsureSlots(vm_, 1);
    wrenSetSlotHandle(vm_, 0, game_class_);
    return call(draw_);
}

Result<void> Vm::encode(int slot, int depth, Writer& writer) {
    if (depth > kMaxDepth) return failure("state is nested too deeply");
    switch (wrenGetSlotType(vm_, slot)) {
        case WREN_TYPE_NULL: writer.tag(Tag::Null); return {};
        case WREN_TYPE_BOOL: writer.tag(wrenGetSlotBool(vm_, slot) ? Tag::True : Tag::False); return {};
        case WREN_TYPE_NUM:
            writer.tag(Tag::Number);
            writer.number(wrenGetSlotDouble(vm_, slot));
            return {};
        case WREN_TYPE_STRING: writer.text(wrenGetSlotString(vm_, slot)); return {};
        case WREN_TYPE_LIST: {
            const int count = wrenGetListCount(vm_, slot);
            writer.tag(Tag::List, static_cast<std::uint32_t>(count));
            for (int i = 0; i < count; ++i) {
                wrenGetListElement(vm_, slot, i, slot + 1);
                if (auto ok = encode(slot + 1, depth + 1, writer); !ok) return ok;
            }
            return {};
        }
        case WREN_TYPE_FOREIGN: {
            int lanes = 0;
            math::f32x4 value;
            if (!read_vec(vm_, slot, lanes, value)) return failure("state holds an object that cannot be saved");
            writer.tag(Tag::Vec, static_cast<std::uint32_t>(lanes));
            writer.floats(reinterpret_cast<const float*>(&value), static_cast<unsigned>(lanes));
            return {};
        }
        default: return failure("state holds a value that cannot be saved (only null, bool, number, string, list and Vec)");
    }
}

Result<void> Vm::decode(int slot, int depth, Reader& reader) {
    if (depth > kMaxDepth) return failure("state is nested too deeply");
    auto tag = reader.tag();
    if (!tag) return std::unexpected{tag.error()};
    switch (*tag) {
        case Tag::Null: wrenSetSlotNull(vm_, slot); return {};
        case Tag::False: wrenSetSlotBool(vm_, slot, false); return {};
        case Tag::True: wrenSetSlotBool(vm_, slot, true); return {};
        case Tag::Number: {
            auto value = reader.number();
            if (!value) return std::unexpected{value.error()};
            wrenSetSlotDouble(vm_, slot, *value);
            return {};
        }
        case Tag::String: {
            auto text = reader.text();
            if (!text) return std::unexpected{text.error()};
            wrenSetSlotBytes(vm_, slot, text->data(), text->size());
            return {};
        }
        case Tag::List: {
            auto count = reader.u32();
            if (!count) return std::unexpected{count.error()};
            wrenSetSlotNewList(vm_, slot);
            for (std::uint32_t i = 0; i < *count; ++i) {
                if (auto ok = decode(slot + 1, depth + 1, reader); !ok) return ok;
                wrenInsertInList(vm_, slot, -1, slot + 1);
            }
            return {};
        }
        case Tag::Vec: {
            auto lanes = reader.u32();
            if (!lanes) return std::unexpected{lanes.error()};
            if (*lanes < 2 || *lanes > 4) return failure("snapshot has a bad vector");
            math::f32x4 value{};
            if (auto ok = reader.floats(reinterpret_cast<float*>(&value), *lanes); !ok) return ok;
            make_vec(vm_, slot, slot + 1, static_cast<int>(*lanes), value);
            return {};
        }
    }
    return failure("snapshot has an unknown tag");
}

Result<Blob> Vm::save() {
    wrenEnsureSlots(vm_, kSlots);
    wrenSetSlotHandle(vm_, 0, game_class_);
    if (auto ok = call(save_); !ok) return std::unexpected{ok.error()};
    Writer writer;
    if (auto ok = encode(0, 0, writer); !ok) return std::unexpected{ok.error()};
    Blob blob{writer.bytes(), writer.signature()};
    save_physics(blob.bytes);
    return blob;
}

void Vm::save_physics(std::vector<std::uint8_t>& out) const {
    if (host_.physics.empty()) return;
    const auto put = [&](std::uint32_t value) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&value);
        out.insert(out.end(), p, p + sizeof value);
    };
    put(static_cast<std::uint32_t>(host_.physics.size()));
    for (std::size_t i = 0; i < host_.physics.size(); ++i) {
        const auto& world = host_.physics[i];
        put(host_.physics_generations[i]);
        const std::size_t at = out.size();
        put(0);
        if (!world) continue;
        world->save(out);
        const auto size = static_cast<std::uint32_t>(out.size() - at - sizeof(std::uint32_t));
        std::memcpy(out.data() + at, &size, sizeof size);
    }
}

Result<void> Vm::load_physics(Reader& reader) {
    std::vector<std::unique_ptr<physics::World>> worlds;
    std::vector<std::uint32_t> generations;
    if (!reader.exhausted()) {
        auto count = reader.u32();
        if (!count) return std::unexpected{count.error()};
        if (*count > 64) return failure("physics state is damaged");
        for (std::uint32_t i = 0; i < *count; ++i) {
            auto generation = reader.u32();
            if (!generation) return std::unexpected{generation.error()};
            generations.push_back(*generation);
            auto size = reader.u32();
            if (!size) return std::unexpected{size.error()};
            if (*size == 0) {
                worlds.emplace_back();
                continue;
            }
            auto bytes = reader.take(*size);
            if (!bytes) return std::unexpected{bytes.error()};
            auto world = physics::World::restore(*bytes);
            if (!world) return std::unexpected{world.error()};
            worlds.push_back(std::move(*world));
        }
    }
    host_.physics = std::move(worlds);
    host_.physics_generations = std::move(generations);
    return {};
}

Result<void> Vm::load(std::span<const std::uint8_t> bytes) {
    wrenEnsureSlots(vm_, kSlots);
    Reader reader{bytes};
    if (auto ok = decode(1, 0, reader); !ok) return ok;
    WrenHandle* state = wrenGetSlotHandle(vm_, 1);
    auto finish = [&](Result<void> result) {
        wrenReleaseHandle(vm_, state);
        return result;
    };
    wrenSetSlotHandle(vm_, 0, game_class_);
    wrenSetSlotHandle(vm_, 1, state);
    if (auto ok = call(spec_of_); !ok) return finish(ok);
    if (wrenGetSlotType(vm_, 0) != WREN_TYPE_STRING) return finish(failure("state does not name a scene"));
    const std::string wanted = wrenGetSlotString(vm_, 0);
    wrenSetSlotHandle(vm_, 0, game_class_);
    if (auto ok = call(spec_); !ok) return finish(ok);
    const bool same = wrenGetSlotType(vm_, 0) == WREN_TYPE_STRING && wanted == wrenGetSlotString(vm_, 0);
    if (!same && !wanted.empty()) {
        wrenEnsureSlots(vm_, kSlots);
        wrenSetSlotHandle(vm_, 0, game_class_);
        wrenSetSlotHandle(vm_, 1, state);
        if (auto ok = call(prepare_); !ok) return finish(ok);
        if (auto ok = transition(wanted, false); !ok) return finish(ok);
    }
    if (auto ok = load_physics(reader); !ok) return finish(ok);
    wrenEnsureSlots(vm_, kSlots);
    wrenSetSlotHandle(vm_, 0, game_class_);
    wrenSetSlotHandle(vm_, 1, state);
    return finish(call(load_));
}

std::string scene_failure(const std::string& message, const std::string& module, const std::string& name) {
    if (message.find("does not implement 'new()'") != std::string::npos) return name + " needs construct new() { super() }";
    if (message.find("Could not find a variable named '" + name + "'") != std::string::npos || message.find("Could not load module '" + module + "'") != std::string::npos) return "scene class " + name + " not found in module " + module;
    return message;
}

}
