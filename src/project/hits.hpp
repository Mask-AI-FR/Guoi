// Turns matches into what the list of results shows: the place, and the part of
// the line around it.
#pragma once

#include "text/matcher.hpp"
#include "text/text.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::project {

struct Hit {
    text::Range range;
    std::string line;     // without the space it starts with; cut when it is long
    std::size_t from = 0; // the match in `line`
    std::size_t to = 0;
    std::vector<std::string> groups; // for a pattern: what its brackets caught, all of it first
};

// Goes through one text from the start to the end, once.
class HitMaker {
public:
    // `with_groups`: the words are a pattern, and a replacement may need them.
    HitMaker(std::string_view text, bool with_groups);
    // The matches have to come in order.
    [[nodiscard]] Hit make(const text::Match& match);

private:
    [[nodiscard]] text::Position go_to(std::size_t offset);

    std::string_view m_text;
    bool m_with_groups;
    int m_line = 0;
    std::size_t m_start = 0; // of the line
    std::size_t m_end = 0;
};

// All matches of one text. Helper threads only.
[[nodiscard]] std::vector<Hit> hits_in(std::string_view text, const text::SearchFor& wanted, std::size_t most);

// To see later whether a file still has this text, without keeping the text.
[[nodiscard]] std::size_t number_of(std::string_view text);

// A file as this app left it after replacing. While it has this text these are
// its matches: a search would also find what stands in the new words.
struct Left {
    std::size_t text = 0; // number_of() it
    std::shared_ptr<const std::vector<Hit>> hits;
};

// How wide one letter is on the screen, together with its accents.
using LetterWidth = float (*)(std::string_view letter);
[[nodiscard]] float width_of(std::string_view words, LetterWidth letter);

// A hit for a row with this much room: the line begins later when its match, and
// something as wide as `behind` that follows it, would be out of sight.
[[nodiscard]] Hit fitted(const Hit& hit, float room, LetterWidth letter, float behind = 0);

} // namespace guoi::project
