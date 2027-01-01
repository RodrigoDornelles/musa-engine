#include "musa-engine/common/text/translations.hpp"

namespace musa {

namespace {

std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t first = text.find_first_not_of(kBlank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

void append_quoted(std::string_view line, std::string& out) {
    const std::size_t open = line.find('"');
    const std::size_t close = line.rfind('"');
    if (open == std::string_view::npos || close <= open) return;
    for (std::size_t i = open + 1; i < close; ++i) {
        char c = line[i];
        if (c == '\\' && i + 1 < close) {
            c = line[++i];
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
        }
        out += c;
    }
}

std::string_view header(std::string_view headers, std::string_view key) {
    while (!headers.empty()) {
        const std::size_t end = headers.find('\n');
        const std::string_view line = headers.substr(0, end);
        headers = end == std::string_view::npos ? std::string_view{} : headers.substr(end + 1);
        const std::size_t colon = line.find(':');
        if (colon != std::string_view::npos && trimmed(line.substr(0, colon)) == key) return trimmed(line.substr(colon + 1));
    }
    return {};
}

std::string_view primary(std::string_view code) { return code.substr(0, code.find('-')); }

}

Catalog parse_po(std::string_view text) {
    enum class Field { None, Context, Id, Str };
    Catalog catalog;
    Field field = Field::None;
    std::string id, str, ignored;
    bool fuzzy = false, unsupported = false, has_id = false;

    const auto commit = [&] {
        if (has_id && !unsupported) {
            if (id.empty()) catalog.name = std::string{header(str, "Language-Name")};
            else if (!str.empty() && !fuzzy) catalog.entries[id] = str;
        }
        id.clear();
        str.clear();
        ignored.clear();
        fuzzy = unsupported = has_id = false;
        field = Field::None;
    };
    const auto target = [&]() -> std::string& { return field == Field::Id ? id : field == Field::Str ? str : ignored; };

    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::string_view line = trimmed(text.substr(0, end));
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        if (line.empty()) {
            commit();
            continue;
        }
        if (line.front() == '#') {
            if (field == Field::Str) commit();
            if (line.starts_with("#,") && line.find("fuzzy") != std::string_view::npos) fuzzy = true;
            continue;
        }
        if (line.starts_with("msgctxt")) {
            if (field == Field::Str) commit();
            field = Field::Context;
            unsupported = true;
        } else if (line.starts_with("msgid_plural")) {
            field = Field::Context;
            unsupported = true;
        } else if (line.starts_with("msgid")) {
            if (field == Field::Str) commit();
            field = Field::Id;
            has_id = true;
        } else if (line.starts_with("msgstr")) {
            field = Field::Str;
        } else if (line.front() != '"') {
            continue;
        }
        append_quoted(line, target());
    }
    commit();
    return catalog;
}

std::string language_code(std::string_view code) {
    std::string out{code};
    bool region = false;
    for (char& c : out) {
        if (c == '_' || c == '-') {
            c = '-';
            region = true;
        } else if (!region && c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        } else if (region && c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

void Translations::clear() { catalogs_.clear(); }

void Translations::add(std::string_view code, Catalog catalog) { catalogs_.insert_or_assign(language_code(code), std::move(catalog)); }

void Translations::set_system(std::string_view code) { system_ = language_code(code); }

void Translations::force(std::string_view code) { forced_ = language_code(code); }

Translations::Catalogs::const_iterator Translations::match() const {
    const std::string& wanted = requested();
    if (const auto found = catalogs_.find(wanted); found != catalogs_.end()) return found;
    if (const auto found = catalogs_.find(primary(wanted)); found != catalogs_.end()) return found;
    for (auto it = catalogs_.begin(); it != catalogs_.end(); ++it) {
        if (primary(it->first) == primary(wanted)) return it;
    }
    return catalogs_.end();
}

const std::string& Translations::language() const {
    const auto found = match();
    return found == catalogs_.end() ? requested() : found->first;
}

std::vector<std::string> Translations::languages() const {
    std::vector<std::string> out;
    for (const auto& [code, catalog] : catalogs_) out.push_back(code);
    return out;
}

std::string_view Translations::name(std::string_view code) const {
    const auto found = catalogs_.find(language_code(code));
    return found == catalogs_.end() || found->second.name.empty() ? code : std::string_view{found->second.name};
}

std::string_view Translations::translate(std::string_view msgid) const {
    const auto catalog = match();
    if (catalog == catalogs_.end()) return msgid;
    const auto found = catalog->second.entries.find(msgid);
    return found == catalog->second.entries.end() ? msgid : std::string_view{found->second};
}

}
