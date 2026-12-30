// Which lines changed between two texts. Pure functions, made to read well:
// moved borders sit where a person would put them. Slow for big texts, so for
// helper threads.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace guoi::git {

// One place where the texts differ: `removed` lines of the old text, from
// `before` on, became `added` lines of the new one, from `now` on.
struct Block {
    int before = 0;
    int removed = 0;
    int now = 0;
    int added = 0;
    friend bool operator==(const Block&, const Block&) = default;
};

// The lines of a text, each with its line break. The last one may have none;
// an empty text has no lines.
[[nodiscard]] std::vector<std::string_view> split_lines(std::string_view text);

// In order, with at least one equal line between two blocks. After `most_steps`
// what was not compared yet counts as changed, so it always ends soon.
[[nodiscard]] std::vector<Block> line_difference(const std::vector<std::string_view>& before,
                                                 const std::vector<std::string_view>& now,
                                                 std::int64_t most_steps = 25'000'000);

} // namespace guoi::git
