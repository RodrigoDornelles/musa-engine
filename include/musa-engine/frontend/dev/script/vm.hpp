#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "musa-engine/frontend/dev/script/host.hpp"
#include "musa-engine/frontend/dev/script/snapshot.hpp"

struct WrenVM;
struct WrenHandle;

namespace musa::script {

struct Blob {
    std::vector<std::uint8_t> bytes;
    std::uint64_t signature = 0;
};

class Vm {
public:
    static Result<std::unique_ptr<Vm>> create(Host& host, std::string_view game_source);
    ~Vm();
    Vm(const Vm&) = delete;
    Vm& operator=(const Vm&) = delete;

    Result<void> update(double dt);
    Result<void> draw();
    Result<Blob> save();
    Result<void> load(std::span<const std::uint8_t> bytes);
    std::size_t capacity() const { return capacity_; }
    void set_capacity(std::size_t bytes) { capacity_ = bytes; }

    Host& host() { return host_; }
    WrenHandle* vec_class(int lanes);
    void error(std::string message) { last_error_ = std::move(message); }

private:
    explicit Vm(Host& host);

    Result<void> run_setups();
    Result<void> transition(const std::string& spec, bool leave);
    Result<void> apply_transitions();
    Result<void> interpret(const char* module, std::string_view source);
    Result<void> call(WrenHandle* method);
    Result<void> encode(int slot, int depth, Writer& writer);
    Result<void> decode(int slot, int depth, Reader& reader);
    void save_physics(std::vector<std::uint8_t>& out) const;
    Result<void> load_physics(Reader& reader);

    Host& host_;
    WrenVM* vm_ = nullptr;
    std::string last_error_;
    std::size_t capacity_ = 16384;
    WrenHandle* game_class_ = nullptr;
    WrenHandle* update_ = nullptr;
    WrenHandle* draw_ = nullptr;
    WrenHandle* save_ = nullptr;
    WrenHandle* load_ = nullptr;
    WrenHandle* ready_ = nullptr;
    WrenHandle* start_ = nullptr;
    WrenHandle* take_ = nullptr;
    WrenHandle* leave_ = nullptr;
    WrenHandle* spec_ = nullptr;
    WrenHandle* spec_of_ = nullptr;
    WrenHandle* prepare_ = nullptr;
    WrenHandle* vec_classes_[3] = {};
    std::size_t setups_run_ = 0;
    unsigned scenes_ = 0;
};

std::string_view engine_source();
std::string scene_failure(const std::string& message, const std::string& module, const std::string& name);

}
