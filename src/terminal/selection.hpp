// What the mouse has selected in a terminal. It stays on its words while new
// rows arrive below, because rows keep their numbers.
#pragma once

#include "terminal/screen.hpp"

#include <compare>
#include <cstdint>
#include <string>

namespace guoi::terminal {

// Before the cell `cell` of a row.
struct Place {
    std::int64_t row = 0;
    int cell = 0;
    friend auto operator<=>(const Place&, const Place&) = default;
};

struct Range {
    Place from;
    Place to; // behind the last cell
    [[nodiscard]] bool empty() const { return !(from < to); }
    friend bool operator==(const Range&, const Range&) = default;
};

// Around the cell at `place`. Both follow a long line over all its rows.
[[nodiscard]] Range word_at(const Screen& screen, Place place);
[[nodiscard]] Range line_at(const Screen& screen, Place place);

// Rows that belong to one long line come without a line break between them.
[[nodiscard]] std::string words_in(const Screen& screen, const Range& range);

class Selection {
public:
    enum class Step { signs, words, lines };

    // With signs, `place` lies between two cells; with words and lines it is
    // the cell under the pointer.
    void begin(const Screen& screen, Place place, Step step);
    void drag_to(const Screen& screen, Place place);
    // From where the last one began, as Shift+click does.
    void extend_to(const Screen& screen, Place place);
    void select(const Screen& screen, const Range& range);
    void clear() { *this = {}; }
    // Forgets it when a program has written over it.
    void check(const Screen& screen);

    [[nodiscard]] bool empty() const { return m_range.empty(); }
    [[nodiscard]] const Range& range() const { return m_range; }

private:
    void remember(const Screen& screen);

    Step m_step = Step::signs;
    Range m_first; // what the press itself selected
    Range m_range;
    // The part that a program could still change, and how it was.
    Range m_open;
    std::string m_words;
    std::uint64_t m_seen = 0;
};

} // namespace guoi::terminal
