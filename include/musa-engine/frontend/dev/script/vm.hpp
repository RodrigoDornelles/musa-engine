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

    Host& host() { return host_; }
    void error(std::string message) { last_error_ = std::move(message); }

private:
    explicit Vm(Host& host);

    Result<void> interpret(const char* module, std::string_view source);
    Result<void> call(WrenHandle* method);
    Result<void> encode(int slot, int depth, Writer& writer);
    Result<void> decode(int slot, int depth, Reader& reader);

    Host& host_;
    WrenVM* vm_ = nullptr;
    std::string last_error_;
    std::size_t capacity_ = 0;
    WrenHandle* game_class_ = nullptr;
    WrenHandle* update_ = nullptr;
    WrenHandle* draw_ = nullptr;
    WrenHandle* save_ = nullptr;
    WrenHandle* load_ = nullptr;
    WrenHandle* capacity_getter_ = nullptr;
    WrenHandle* ready_ = nullptr;
};

std::string_view prelude_source();

}
