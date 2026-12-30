// What can be offered without asking anybody: words, keywords and snippets.
#pragma once

#include "complete/ranking.hpp"
#include "syntax/language.hpp"
#include "text/text.hpp"

#include <string>
#include <vector>

namespace guoi::complete {

// Where the word being typed stands.
struct Spot {
    const syntax::Language* language = nullptr;
    std::string path;
    std::string word;
    bool member = false;     // after '.', '->' or '::', where only names of that thing make sense
    bool line_start = false; // nothing but spaces before it
};

[[nodiscard]] Spot spot_at(const text::Text& text, text::Position word_begin, const syntax::Language& language);

// `known_members`: a source already said what belongs to this thing, so any
// other word would be wrong.
[[nodiscard]] std::vector<Candidate> own_items(const Spot& spot, const Nearby& nearby, bool known_members);

} // namespace guoi::complete
