#include "look/fonts.hpp"

#include "look/file_icons.hpp"
#include "look/tokens.hpp"
#include "platform/process.hpp"
#include "platform/tasks.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <string_view>
#include <utility>

namespace guoi::look {

namespace {

constexpr double kPatience = 5;

void add_fonts_for(const std::string& kind, std::vector<std::string>& paths) {
    const platform::Finished answer = platform::run({.words = {"fc-match", "-s", "-f", "%{file}\n", kind}}, kPatience, 1u << 20);
    std::string_view rest = answer.output;
    while (!rest.empty()) {
        const std::size_t end = std::min(rest.find('\n'), rest.size());
        const std::string path(rest.substr(0, end));
        if (path.starts_with('/') && std::ranges::count(paths, path) == 0) paths.push_back(path);
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
}

} // namespace

std::vector<std::string> fonts_of_this_computer() {
    std::vector<std::string> paths;
    for (const char* kind : {"monospace", "sans-serif", "emoji"}) add_fonts_for(kind, paths);
    return paths;
}

void load_fonts() {
    prepare_file_icons();
    // Fails open: without an answer the short list inside bamboui stays, and a
    // sign that no font has shows as an empty box.
    platform::in_background([] { return fonts_of_this_computer(); }, [](std::vector<std::string> paths) {
        if (paths.empty()) return;
        bamboo::txt::api::set_fallback_fonts(std::move(paths));
        platform::repaint();
    });
}

} // namespace guoi::look
