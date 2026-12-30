// The colours of every line of an open file, on the window thread. They move
// along while somebody types, until the parser has read the new text. Lines
// nobody has looked at yet are only counted, so a huge file costs little.
#pragma once

#include "syntax/painter.hpp"
#include "syntax/syntax.hpp"

#include <cstddef>
#include <vector>

namespace guoi::syntax {

class LineColours {
public:
    // A new text. No line has colours yet.
    void reset(int count);
    [[nodiscard]] int count() const { return m_count; }

    // Null for a line without colours yet, and outside the text.
    [[nodiscard]] const std::vector<Span>* find(int line) const;
    void set(int line, std::vector<Span> spans);
    void forget(Lines lines);
    // The parts of `within` that have no colours yet.
    [[nodiscard]] std::vector<Lines> unknown(Lines within) const;

    // Follows one edit. `goes_on`: the new text continues the word before it.
    void move(const text::Change& change, bool goes_on);

private:
    struct Row {
        bool known = false;
        std::vector<Span> spans;
    };
    // Some hundred lines. Without rows, none of them is known.
    struct Block {
        int count = 0;
        std::vector<Row> rows;
    };
    struct Place {
        std::size_t block = 0;
        int row = 0;
    };
    [[nodiscard]] Place place(int line) const;
    [[nodiscard]] const Row* row(int line) const;
    Row& open_row(int line);
    void erase(int first, int last);
    void insert(int at, int count, bool known);
    void split(std::size_t block);
    void move_inside_line(const text::Change& change, bool goes_on);

    std::vector<Block> m_blocks;
    int m_count = 0;
    // Lines are asked for one after the other, so the search starts here.
    mutable std::size_t m_near_block = 0;
    mutable int m_near_line = 0;
};

} // namespace guoi::syntax
