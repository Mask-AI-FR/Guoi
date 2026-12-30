// Closing brackets and quotes that are typed for the user.
#pragma once

#include "text/text.hpp"

#include <string_view>
#include <vector>

namespace guoi::editor {

// The sign that closes `opening`, or 0 when it opens nothing.
[[nodiscard]] char closing_of(char opening);
[[nodiscard]] bool is_quote(char sign);
// The bracket that `closing` closes, or 0.
[[nodiscard]] char opening_of(char closing);

// Whether the closing sign should appear by itself when `opening` is typed
// between these two parts of a line. `in_words`: inside a string or a comment.
[[nodiscard]] bool closes_itself(char opening, std::string_view before, std::string_view after, bool in_words);

// The closing signs the editor put in by itself. Typing such a sign right there
// steps over it instead of making a second one.
class Closers {
public:
    // More at once are not remembered, so at more cursors than this nobody may
    // put them in: some cursors would step over the sign, the others double it.
    static constexpr std::size_t kMostAtOnce = 256;

    void add(const std::vector<std::size_t>& places);
    [[nodiscard]] bool has(std::size_t place) const;
    void follow(const std::vector<text::Change>& changes);

private:
    std::vector<std::size_t> m_places;
};

} // namespace guoi::editor
