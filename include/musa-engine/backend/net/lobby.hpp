#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace musa::net {

struct LobbyRoom {
    std::string username;
    std::string game_name;
    std::string core_name;
    std::string host;
    std::string mitm_session;
    std::string mitm_host;
    std::string country;
    unsigned host_method = 0;
    unsigned port = 0;
    unsigned mitm_port = 0;
    unsigned players = 0;
    bool password = false;
    bool connectable = true;

    bool relayed() const { return !mitm_session.empty() && host_method == 3; }
};

std::vector<LobbyRoom> parse_lobby(std::string_view json);

}
