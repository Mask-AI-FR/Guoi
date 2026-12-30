// What went off the top of a terminal's screen. Rows have a number that never
// changes while new ones arrive, so a selection stays on its words.
#pragma once

#include "terminal/line.hpp"

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace guoi::terminal {

class History {
public:
    explicit History(int most_rows) : m_most(most_rows) {}

    void add(Line row);
    // The newest row, when the screen has room for it again.
    [[nodiscard]] std::optional<Line> take();
    [[nodiscard]] const Line* newest() const { return m_rows.empty() ? nullptr : &m_rows.back(); }
    void clear();

    [[nodiscard]] std::int64_t first() const { return m_first; } // number of the oldest row
    [[nodiscard]] std::int64_t end() const { return m_first + static_cast<std::int64_t>(m_rows.size()); }
    [[nodiscard]] const Line& row(std::int64_t number) const { return m_rows[static_cast<std::size_t>(number - m_first)]; }

    // Breaks long rows anew for another width. `follow` is a row somebody looks
    // at; the answer is its new number.
    std::int64_t set_columns(int before, int now, std::int64_t follow);

private:
    std::deque<Line> m_rows;
    std::int64_t m_first = 0;
    int m_most;
};

} // namespace guoi::terminal
