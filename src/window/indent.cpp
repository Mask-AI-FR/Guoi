#include "window/indent.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace guoi::window {

namespace {

constexpr int kLinesRead = 2000;
constexpr int kWidest = 8;

} // namespace

Indent guess_indent(const text::Text& text, Indent usual) {
    int with_tabs = 0;
    int with_spaces = 0;
    // How often a line stands this much deeper than the one above it.
    std::array<int, kWidest + 1> steps{};
    int above = 0;
    const int count = std::min(text.line_count(), kLinesRead);
    for (int i = 0; i < count; ++i) {
        const std::string line = text.line(i);
        const std::size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        if (line.front() == '\t') {
            ++with_tabs;
            continue;
        }
        const int depth = static_cast<int>(first);
        // One space more is how comments line up, not a step.
        if (depth >= 2) ++with_spaces;
        if (const int step = depth - above; step >= 2 && step <= kWidest) ++steps[static_cast<std::size_t>(step)];
        above = depth;
    }
    if (with_tabs == 0 && with_spaces == 0) return usual;
    if (with_tabs > with_spaces) return {true, usual.size};
    const auto most = std::max_element(steps.begin(), steps.end());
    if (*most == 0) return {false, usual.size};
    return {false, static_cast<int>(most - steps.begin())};
}

} // namespace guoi::window
