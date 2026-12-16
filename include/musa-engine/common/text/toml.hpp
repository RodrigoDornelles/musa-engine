#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace musa {

struct TomlEntry {
    std::string table;
    std::string key;
    std::string value;
    bool quoted = false;
};

std::vector<TomlEntry> parse_toml(std::string_view text);

}
