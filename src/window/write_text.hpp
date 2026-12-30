// Writing one text to disk. No questions here: it says what is in the way.
#pragma once

#include "text/encoding.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace guoi::window {

// Copied out of the open file, so a helper thread can work with it.
struct WriteJob {
    std::string path;
    text::Text text;
    text::Format format;
    std::uint64_t stamp = 0;    // of the file as we know it; 0: there was none
    bool over_changes = false;  // also when somebody else wrote to the file
    bool lose_signs = false;    // also when the encoding has no place for some
};

struct Written {
    enum class Outcome { done, changed_on_disk, signs_missing, failed };
    Outcome outcome = Outcome::failed;
    std::uint64_t stamp = 0;
    int lost = 0;       // signs that would become '?'
    std::string reason; // why it is not done, in plain words
};

// Blocks: only from a helper thread.
[[nodiscard]] Written write_text(const WriteJob& job);

using TextEdits = std::vector<std::pair<text::Range, std::string>>;
// Takes away the spaces at the ends of lines. The line somebody is typing on
// keeps them: the next word would otherwise stick to the one before.
[[nodiscard]] TextEdits trim_ends(const text::Text& text, text::Position caret);

} // namespace guoi::window
