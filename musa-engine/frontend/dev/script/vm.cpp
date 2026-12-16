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
    "import \"musa\" for Math, Vec2, Vec3, Vec4, Random, Engine, Button, Axis, Input, Multiplayer, PixelFormat, Texture, Model, Voxels, Actor, Draw, Camera, Game, Scatter, Collision, Layer, Hit, Shader, Wind, Particles, Grass, Terrain, Sun, Load, Scheduler, Task\n";
constexpr int kMaxDepth = 40;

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

WrenLoadModuleResult on_load_module(WrenVM* vm, const char* name) {
    WrenLoadModuleResult result{};
    Host& host = self(vm).host();
    const std::filesystem::path relative = std::filesystem::path{name}.replace_extension(".wren");
    if (relative.is_absolute()) return result;
    for (const auto& part : relative) {
        if (part == "..") return result;
    }
    const std::filesystem::path path = host.script_dir / relative;
    auto text = read_text(path);
    if (!text) return result;
    host.modules.push_back(path);
    const std::string source = std::string{kEngineImports} + *text;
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
    for (WrenHandle* handle : {game_class_, update_, draw_, save_, load_, capacity_getter_, ready_}) {
        if (handle) wrenReleaseHandle(vm_, handle);
    }
    wrenFreeVM(vm_);
}

Result<std::unique_ptr<Vm>> Vm::create(Host& host, std::string_view game_source) {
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
    vm->vm_ = wrenNewVM(&config);

    if (auto ok = vm->interpret(kEngineModule, prelude_source()); !ok) return failure("prelude: " + ok.error());
    if (auto ok = vm->interpret("main", std::string{kEngineImports} + std::string{game_source}); !ok) return std::unexpected{ok.error()};

    WrenVM* w = vm->vm_;
    wrenEnsureSlots(w, 1);
    wrenGetVariable(w, kEngineModule, "Game", 0);
    vm->game_class_ = wrenGetSlotHandle(w, 0);
    vm->update_ = wrenMakeCallHandle(w, "update_(_)");
    vm->draw_ = wrenMakeCallHandle(w, "draw_()");
    vm->save_ = wrenMakeCallHandle(w, "save_()");
    vm->load_ = wrenMakeCallHandle(w, "load_(_)");
    vm->capacity_getter_ = wrenMakeCallHandle(w, "capacity_");
    vm->ready_ = wrenMakeCallHandle(w, "ready_");

    wrenEnsureSlots(w, 1);
    wrenSetSlotHandle(w, 0, vm->game_class_);
    if (auto ok = vm->call(vm->ready_); !ok) return std::unexpected{ok.error()};
    if (!wrenGetSlotBool(w, 0)) return failure("the script never called Game.run(...)");

    wrenSetSlotHandle(w, 0, vm->game_class_);
    if (auto ok = vm->call(vm->capacity_getter_); !ok) return std::unexpected{ok.error()};
    vm->capacity_ = static_cast<std::size_t>(wrenGetSlotDouble(w, 0));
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
    return call(update_);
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
    return Blob{writer.bytes(), writer.signature()};
}

Result<void> Vm::load(std::span<const std::uint8_t> bytes) {
    wrenEnsureSlots(vm_, kSlots);
    Reader reader{bytes};
    if (auto ok = decode(1, 0, reader); !ok) return ok;
    wrenSetSlotHandle(vm_, 0, game_class_);
    return call(load_);
}

}
