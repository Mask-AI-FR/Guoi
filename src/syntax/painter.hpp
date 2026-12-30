// Turns a tree into colours for some lines.
#pragma once

#include "syntax/grammar.hpp"
#include "syntax/lines.hpp"
#include "syntax/syntax.hpp"
#include "syntax/unread.hpp"

#include <span>
#include <vector>

namespace guoi::syntax {

// The colours of some lines: one list per line, from `first` on.
struct Rows {
    int first = 0;
    std::vector<std::vector<Span>> spans;
};

// A longer line is not made for people. It stays plain: painting it would take
// longer than anybody waits.
inline constexpr std::size_t kLongestLine = 20'000;

// Several languages can paint over each other: first the file, then what is
// embedded in it.
class Painter {
public:
    Painter(const text::Text& text, Lines lines);

    // With `only`, nothing outside of these ranges is painted.
    void add(const Grammar& grammar, TSNode root, const std::vector<TSRange>* only = nullptr);
    // A guess by the signs: everywhere, or for the places where the parser is lost.
    void add(const Rows& guess);
    void add(const Rows& guess, const std::vector<Unread>& places);
    // Takes the colours away again.
    void clear(const std::vector<TSRange>& ranges);
    void fill(std::size_t start, std::size_t end, Kind kind);
    // Plain outside of the lines.
    [[nodiscard]] Kind kind(std::size_t at) const;
    [[nodiscard]] Rows rows() const;

    [[nodiscard]] Lines lines() const { return m_lines; }
    [[nodiscard]] std::size_t from() const { return m_from; }
    [[nodiscard]] std::size_t to() const { return m_from + m_kinds.size(); }

private:
    struct Piece {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::uint32_t inside = 0; // how many nodes it holds
        std::uint32_t rank = 0;
        Kind kind = Kind::plain;
        bool is_ours = false;
        bool gives_way = false;
        bool covers = false;
    };
    void collect(const Grammar& grammar, const TSQueryMatch& match, std::vector<Piece>& pieces) const;
    // Of pieces that lie at one place and belong together.
    [[nodiscard]] static const Piece& best_of(std::span<const Piece> pieces);
    void paint(std::vector<Piece>& pieces, const std::vector<TSRange>* only);
    void fill(const Piece& piece, const std::vector<TSRange>* only);
    [[nodiscard]] bool has_colour(std::size_t at) const { return !looks_plain(kind(at)); }
    [[nodiscard]] std::vector<Span> row(std::size_t from, std::size_t to) const;

    text::Text m_text;
    NodeText m_words;
    Lines m_lines;
    std::size_t m_from = 0;
    std::vector<Kind> m_kinds; // one per byte
};

} // namespace guoi::syntax
