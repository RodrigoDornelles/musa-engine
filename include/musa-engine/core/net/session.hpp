#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace musa::net {

enum class LinkState : std::uint8_t { Offline, Browsing, Hosting, Joining, Connected };

enum class Listing : std::uint8_t { Idle, Loading, Ready, Failed };

struct RoomInfo {
    std::string name;
    std::string region;
    unsigned players = 1;
    unsigned capacity = 2;
    bool joinable = true;
};

struct Message {
    std::uint16_t from = 0;
    std::string text;
};

class Session {
public:
    virtual ~Session() = default;

    virtual void update(float dt) = 0;
    virtual LinkState state() const = 0;
    virtual std::uint8_t player_id() const = 0;
    virtual std::uint8_t player_count() const = 0;
    virtual bool is_host() const = 0;

    virtual void refresh() = 0;
    virtual Listing listing() const = 0;
    virtual std::span<const RoomInfo> rooms() const = 0;
    virtual void create_room(const std::string& name, unsigned capacity) = 0;
    virtual void join_room(std::size_t index) = 0;
    virtual void leave() = 0;

    virtual void send(std::string_view) {}
    virtual bool receive(Message&) { return false; }
    virtual std::span<const std::uint16_t> peers() const { return {}; }
};

class OfflineSession final : public Session {
public:
    void update(float) override {}
    LinkState state() const override { return LinkState::Offline; }
    std::uint8_t player_id() const override { return 0; }
    std::uint8_t player_count() const override { return 1; }
    bool is_host() const override { return true; }

    void refresh() override {}
    Listing listing() const override { return Listing::Idle; }
    std::span<const RoomInfo> rooms() const override { return {}; }
    void create_room(const std::string&, unsigned) override {}
    void join_room(std::size_t) override {}
    void leave() override {}
};

}
