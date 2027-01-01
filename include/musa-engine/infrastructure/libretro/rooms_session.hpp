#pragma once

#include <deque>
#include <string>
#include <vector>

#include "libretro.h"
#include "musa-engine/backend/net/lobby.hpp"
#include "musa-engine/core/net/session.hpp"

namespace musa::libretro {

using Environment = bool (*)(unsigned, void*);

class RoomsSession final : public net::Session {
public:
    RoomsSession(Environment environment, std::string game_name);
    ~RoomsSession() override;
    RoomsSession(const RoomsSession&) = delete;
    RoomsSession& operator=(const RoomsSession&) = delete;

    static void register_packets(Environment environment);

    void update(float dt) override;
    net::LinkState state() const override { return state_; }
    std::uint8_t player_id() const override { return player_id_; }
    std::uint8_t player_count() const override { return player_count_; }
    bool is_host() const override { return player_id_ == 0; }

    void refresh() override;
    net::Listing listing() const override { return listing_; }
    std::span<const net::RoomInfo> rooms() const override { return rooms_; }
    void create_room(const std::string& name, unsigned capacity) override;
    void join_room(std::size_t index) override;
    void leave() override;

    void send(std::string_view text) override;
    bool receive(net::Message& out) override;
    std::span<const std::uint16_t> peers() const override { return peers_; }

    void on_start(std::uint16_t client, retro_netpacket_send_t send, retro_netpacket_poll_receive_t poll);
    void on_receive(std::string_view text, std::uint16_t client);
    void on_stop();
    bool on_connected(std::uint16_t client);
    void on_disconnected(std::uint16_t client);

private:
    struct Address {
        std::string host;
        unsigned port = 0;
        std::string session;
    };

    void read_lobby();

    Environment environment_;
    std::string game_name_;
    net::LinkState state_ = net::LinkState::Offline;
    net::Listing listing_ = net::Listing::Idle;
    std::uint8_t player_id_ = 0;
    std::uint8_t player_count_ = 1;
    retro_netpacket_poll_receive_t poll_ = nullptr;
    retro_netpacket_send_t send_ = nullptr;
    std::deque<net::Message> inbox_;
    std::vector<std::uint16_t> peers_;
    std::vector<net::RoomInfo> rooms_;
    std::vector<Address> addresses_;
};

}
