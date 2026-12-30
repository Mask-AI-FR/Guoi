// Everything the view of a difference needs to know about two texts, worked out
// once on a helper thread. It never changes after that.
#pragma once

#include "git/line_difference.hpp"
#include "git/repository.hpp"
#include "git/word_difference.hpp"
#include "syntax/syntax.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::git {

inline constexpr int kTab = 4;
inline constexpr int kLongestShown = 3000; // cells; longer lines were made by a program, and are cut

struct Comparison {
    Versions versions;
    std::string before_text; // the lines point into these two
    std::string now_text;
    std::vector<std::string_view> before;
    std::vector<std::string_view> now;
    std::vector<Block> blocks;
    AllMarks marks;
    int widest = 0; // cells of the longest line
};
[[nodiscard]] std::shared_ptr<const Comparison> compare(Versions versions);

struct Colours {
    std::vector<std::vector<syntax::Span>> before; // by line; empty for plain text
    std::vector<std::vector<syntax::Span>> now;
};
[[nodiscard]] std::shared_ptr<const Colours> colours_of(const Comparison& comparison, const std::string& path);

// A line as it is shown: without its break.
[[nodiscard]] std::string_view shown_line(std::string_view line);
[[nodiscard]] bool has_break(std::string_view line);

} // namespace guoi::git
