// One short file in every language: tests/syntax/samples.
#pragma once

#include "platform/files.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::test {

struct Sample {
    std::string language;
    std::string file_name;
    std::string text;
};

// Each file starts with a line such as "=====python orders.py".
inline void add_samples(std::string_view from, std::vector<Sample>& out) {
    constexpr std::string_view kMark = "=====";
    while (from.starts_with(kMark)) {
        const std::size_t line = from.find('\n');
        const std::string_view title = from.substr(kMark.size(), line - kMark.size());
        const std::size_t space = title.find(' ');
        std::size_t end = from.find("\n=====", line);
        if (end == std::string_view::npos) end = from.size() - 1;
        out.push_back({std::string(title.substr(0, space)), std::string(title.substr(space + 1)), std::string(from.substr(line + 1, end - line))});
        from.remove_prefix(end + 1);
    }
}

inline std::vector<Sample> samples() {
    // The resources of a build link to the folder of the source with the
    // languages. The tests are next to it.
    std::error_code error;
    const auto languages = std::filesystem::canonical(platform::resource_folder() / "languages", error);
    std::vector<Sample> out;
    for (const char* name : {"code.txt", "data.txt", "simple.txt", "rare.txt"}) {
        if (const auto text = platform::read_file(languages.parent_path() / "tests/syntax/samples" / name)) add_samples(*text, out);
    }
    return out;
}

} // namespace guoi::test
