#include "musa-engine/frontend/machine/libretro/rooms_session.hpp"

#include <algorithm>
#include <cctype>

#include "musa-engine/frontend/machine/libretro/dopo_netplay.h"

namespace musa::libretro {

namespace {

RoomsSession* instance = nullptr;

constexpr const char* kProtocol = "musa-1";

void packet_start(std::uint16_t client, retro_netpacket_send_t, retro_netpacket_poll_receive_t poll) {
    if (instance) instance->on_start(client, poll);
}
void packet_receive(const void*, size_t, std::uint16_t) {}
void packet_stop() {
    if (instance) instance->on_stop();
}
bool packet_connected(std::uint16_t client) { return instance ? instance->on_connected(client) : false; }
void packet_disconnected(std::uint16_t client) {
    if (instance) instance->on_disconnected(client);
}

bool same_text(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

}

void RoomsSession::register_packets(Environment environment) {
    static const retro_netpacket_callback callbacks{packet_start, packet_receive, packet_stop, nullptr, packet_connected, packet_disconnected, kProtocol};
    environment(RETRO_ENVIRONMENT_SET_NETPACKET_INTERFACE, const_cast<retro_netpacket_callback*>(&callbacks));
}

RoomsSession::RoomsSession(Environment environment, std::string game_name) : environment_{environment}, game_name_{std::move(game_name)} { instance = this; }

RoomsSession::~RoomsSession() {
    if (instance == this) instance = nullptr;
}

void RoomsSession::on_start(std::uint16_t client, retro_netpacket_poll_receive_t poll) {
    poll_ = poll;
    player_id_ = static_cast<std::uint8_t>(client);
    player_count_ = client == 0 ? 1 : static_cast<std::uint8_t>(client + 1);
    state_ = net::LinkState::Connected;
}

void RoomsSession::on_stop() {
    poll_ = nullptr;
    player_id_ = 0;
    player_count_ = 1;
    state_ = net::LinkState::Offline;
}

bool RoomsSession::on_connected(std::uint16_t) {
    if (player_id_ == 0) player_count_ = static_cast<std::uint8_t>(std::min<unsigned>(player_count_ + 1, 255));
    return true;
}

void RoomsSession::on_disconnected(std::uint16_t) {
    if (player_id_ == 0 && player_count_ > 1) --player_count_;
}

void RoomsSession::refresh() {
    dopo_netplay_lobby lobby{};
    lobby.refresh = true;
    listing_ = environment_(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, &lobby) ? net::Listing::Loading : net::Listing::Failed;
    if (state_ == net::LinkState::Offline && listing_ == net::Listing::Loading) state_ = net::LinkState::Browsing;
}

void RoomsSession::read_lobby() {
    dopo_netplay_lobby lobby{};
    if (!environment_(DOPO_ENVIRONMENT_NETPLAY_GET_LOBBY, &lobby) || lobby.state == DOPO_NETPLAY_LOBBY_FAILED) {
        listing_ = net::Listing::Failed;
        return;
    }
    if (lobby.state != DOPO_NETPLAY_LOBBY_READY) return;
    rooms_.clear();
    addresses_.clear();
    const std::string json = lobby.json ? std::string{lobby.json, lobby.size} : std::string{};
    for (const net::LobbyRoom& found : net::parse_lobby(json)) {
        if (!found.connectable || !same_text(found.game_name, game_name_)) continue;
        net::RoomInfo info;
        info.name = found.username.empty() ? "?" : found.username;
        info.region = found.relayed() ? upper(found.mitm_host.substr(0, found.mitm_host.find('.'))) : found.country.empty() ? "WEB" : upper(found.country);
        info.players = found.players;
        info.capacity = 2;
        info.joinable = !found.password && found.players < info.capacity;
        rooms_.push_back(std::move(info));
        addresses_.push_back(found.relayed() ? Address{found.mitm_host, found.mitm_port, found.mitm_session} : Address{found.host, found.port, {}});
    }
    listing_ = net::Listing::Ready;
}

void RoomsSession::update(float) {
    if (listing_ == net::Listing::Loading) read_lobby();
    if (poll_) poll_();
}

void RoomsSession::create_room(const std::string&, unsigned capacity) {
    leave();
    dopo_netplay_room request{};
    request.game_name = game_name_.c_str();
    request.port = 0;
    request.listed = true;
    request.relay = nullptr;
    request.max_players = capacity;
    if (environment_(DOPO_ENVIRONMENT_NETPLAY_POST_LOBBY, &request)) state_ = net::LinkState::Hosting;
}

void RoomsSession::join_room(std::size_t index) {
    if (index >= addresses_.size() || !rooms_[index].joinable) return;
    leave();
    const Address& address = addresses_[index];
    dopo_netplay_join request{};
    request.host = address.host.c_str();
    request.port = static_cast<std::uint16_t>(address.port);
    request.mitm_session = address.session.c_str();
    if (environment_(DOPO_ENVIRONMENT_NETPLAY_CONNECT, &request)) state_ = net::LinkState::Joining;
}

void RoomsSession::leave() {
    if (state_ == net::LinkState::Hosting || state_ == net::LinkState::Joining || state_ == net::LinkState::Connected) {
        environment_(DOPO_ENVIRONMENT_NETPLAY_DISCONNECT, nullptr);
    }
    on_stop();
}

}
