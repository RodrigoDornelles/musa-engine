#include <algorithm>
#include <charconv>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Hunk {
    std::string patch;
    std::size_t body_line = 0;
    std::size_t first = 0;
    std::size_t removed = 0;
    std::vector<std::string> body;
};

std::vector<std::string> read_lines(const fs::path& path)
{
    std::ifstream in{path, std::ios::binary};
    if (!in)
        throw Error{std::format("{}: error: cannot open file", path.string())};
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);)
        lines.push_back(line);
    return lines;
}

std::size_t number(std::string_view text, const std::string& where)
{
    std::size_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value == 0)
        throw Error{where + ": error: expected a line number or range"};
    return value;
}

void parse(const fs::path& path, std::map<std::string, std::vector<Hunk>>& hunks)
{
    const std::vector<std::string> lines = read_lines(path);
    for (std::size_t i = 0; i < lines.size(); i++) {
        const std::size_t at = lines[i].find("@patch ");
        if (at == std::string::npos)
            continue;
        const std::string where = std::format("{}:{}", path.string(), i + 1);
        std::istringstream directive{lines[i].substr(at + 7)};
        std::string file, range;
        directive >> file >> range;
        const std::size_t dash = range.find('-');
        Hunk hunk{.patch = path.string()};
        hunk.first = number(std::string_view{range}.substr(0, dash), where);
        if (dash != std::string::npos) {
            const std::size_t last = number(std::string_view{range}.substr(dash + 1), where);
            if (last < hunk.first)
                throw Error{where + ": error: range ends before it starts"};
            hunk.removed = last - hunk.first + 1;
        }
        while (i < lines.size() && lines[i].find("*/") == std::string::npos)
            i++;
        hunk.body_line = i + 2;
        for (i++; i < lines.size() && lines[i].find("@endpatch") == std::string::npos; i++)
            hunk.body.push_back(lines[i]);
        if (i >= lines.size())
            throw Error{where + ": error: missing @endpatch"};
        hunks[file].push_back(std::move(hunk));
    }
}

std::string apply(const fs::path& source, std::vector<Hunk> hunks)
{
    const std::vector<std::string> lines = read_lines(source);
    std::ranges::stable_sort(hunks, {}, &Hunk::first);
    std::string out = std::format("#line 1 \"{}\"\n", source.generic_string());
    std::size_t next = 1;
    const auto copy_until = [&](std::size_t line) {
        for (; next < line; next++)
            out += lines[next - 1] + '\n';
    };
    for (const Hunk& hunk : hunks) {
        if (hunk.first < next || hunk.first + hunk.removed > lines.size() + 1)
            throw Error{std::format("{}: error: hunk at line {} of {} overlaps or is out of range", hunk.patch, hunk.first, source.string())};
        copy_until(hunk.first);
        out += std::format("#line {} \"{}\"\n", hunk.body_line, fs::path{hunk.patch}.generic_string());
        for (const std::string& line : hunk.body)
            out += line + '\n';
        next += hunk.removed;
        out += std::format("#line {} \"{}\"\n", next, source.generic_string());
    }
    copy_until(lines.size() + 1);
    return out;
}

void write_if_changed(const fs::path& path, const std::string& content)
{
    if (std::ifstream in{path, std::ios::binary}; in && std::string{std::istreambuf_iterator<char>{in}, {}} == content)
        return;
    fs::create_directories(path.parent_path());
    std::ofstream out{path, std::ios::binary};
    out << content;
    out.close();
    if (!out)
        throw Error{std::format("{}: error: cannot write file", path.string())};
}

}

int main(int argc, char** argv)
{
    try {
        if (argc < 5 || std::string_view{argv[1]} != "--source" || std::string_view{argv[3]} != "--output")
            throw Error{"usage: patch --source <dir> --output <dir> <patch>..."};
        const fs::path source{argv[2]}, output{argv[4]};
        std::map<std::string, std::vector<Hunk>> hunks;
        for (int i = 5; i < argc; i++)
            parse(argv[i], hunks);
        for (const auto& entry : fs::recursive_directory_iterator{source / "src"}) {
            if (!entry.is_regular_file())
                continue;
            const std::string name = fs::relative(entry.path(), source).generic_string();
            const auto found = hunks.find(name);
            std::ifstream in{entry.path(), std::ios::binary};
            write_if_changed(output / name, found == hunks.end() ? std::string{std::istreambuf_iterator<char>{in}, {}} : apply(entry.path(), found->second));
            if (found != hunks.end())
                hunks.erase(found);
        }
        if (!hunks.empty())
            throw Error{std::format("error: patched file {} does not exist", hunks.begin()->first)};
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
