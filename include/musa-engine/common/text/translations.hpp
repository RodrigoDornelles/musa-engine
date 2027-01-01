#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace musa {

struct Catalog {
    std::map<std::string, std::string, std::less<>> entries;
    std::string name;
};

Catalog parse_po(std::string_view text);
std::string language_code(std::string_view code);

class Translations {
public:
    void clear();
    void add(std::string_view code, Catalog catalog);
    void set_system(std::string_view code);
    void force(std::string_view code);

    const std::string& system() const { return system_; }
    const std::string& forced() const { return forced_; }
    const std::string& language() const;
    std::vector<std::string> languages() const;
    std::string_view name(std::string_view code) const;
    std::string_view translate(std::string_view msgid) const;

private:
    using Catalogs = std::map<std::string, Catalog, std::less<>>;

    const std::string& requested() const { return forced_.empty() ? system_ : forced_; }
    Catalogs::const_iterator match() const;

    Catalogs catalogs_;
    std::string system_ = "en";
    std::string forced_;
};

}
