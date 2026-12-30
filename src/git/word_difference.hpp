// Which words changed inside lines that were replaced. Pure functions, for
// helper threads.
#pragma once

#include "git/line_difference.hpp"

#include <string_view>
#include <unordered_map>
#include <vector>

namespace guoi::git {

struct Piece { // bytes of a line
    int from = 0;
    int to = 0;
    friend bool operator==(const Piece&, const Piece&) = default;
};

struct WordMarks {
    std::vector<Piece> before;
    std::vector<Piece> now;
};

// Empty when the two lines have too little in common: then all of it changed,
// and marking nearly everything would say nothing.
[[nodiscard]] WordMarks changed_words(std::string_view before, std::string_view now);

// Which old line of a replaced block became which new one, in order. Lines that
// look like none of the others have no pair.
struct LinePair {
    int before = 0;
    int now = 0;
    friend bool operator==(const LinePair&, const LinePair&) = default;
};
[[nodiscard]] std::vector<LinePair> pair_lines(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now);

// The marks of a whole difference, by number of the line.
struct AllMarks {
    std::unordered_map<int, std::vector<Piece>> before;
    std::unordered_map<int, std::vector<Piece>> now;
    std::vector<LinePair> pairs; // which old line became which new one, from top to bottom
};
[[nodiscard]] AllMarks mark_words(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now, const std::vector<Block>& blocks);

} // namespace guoi::git
