// An explanation as servers write it, in Markdown, read into short passages
// that a card can draw. Links, pictures and other markup are left out, and signs
// that nobody can see get a picture: the text may come from a stranger's code.
#pragma once

#include "syntax/syntax.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::lsp {

struct Piece {
    enum class Look : std::uint8_t { plain, strong, emphasis, code };
    std::string words;
    Look look = Look::plain;
    syntax::Kind kind = syntax::Kind::plain; // the colour of a piece of code
    friend bool operator==(const Piece&, const Piece&) = default;
};

struct Passage {
    enum class Kind : std::uint8_t { text, heading, item, code, line };
    Kind kind = Kind::text;
    std::vector<std::vector<Piece>> lines; // what the author put on lines of their own
    int depth = 0;    // of an item, 0 = outermost
    std::string mark; // in front of an item: "•" or "3."
};

// `language` is the one of the file, for code that does not say its own.
// Colours the code in it, so it is work for helper threads.
[[nodiscard]] std::vector<Passage> read_passages(std::string_view markdown, const syntax::Language& language);

} // namespace guoi::lsp
