// Ranges of lines, and sets of them.
#pragma once

#include "text/text.hpp"

#include <vector>

namespace guoi::syntax {

// Lines from `first` to before `last`.
struct Lines {
    int first = 0;
    int last = 0;
    [[nodiscard]] bool empty() const { return first >= last; }
    [[nodiscard]] int count() const { return empty() ? 0 : last - first; }
    friend bool operator==(const Lines&, const Lines&) = default;
};

[[nodiscard]] Lines common(Lines a, Lines b);

// Where a line is after an edit. A removed line ends up where the edit began.
[[nodiscard]] int moved(int line, const text::Change& change);

// Lines that still have to be painted.
class LineSet {
public:
    void add(Lines lines);
    void add(const LineSet& other);
    void remove(Lines lines);
    void move(const text::Change& change);
    void clear() { m_parts.clear(); }

    [[nodiscard]] bool empty() const { return m_parts.empty(); }
    [[nodiscard]] const std::vector<Lines>& parts() const { return m_parts; } // in order, never touching
    [[nodiscard]] LineSet inside(Lines lines) const;
    // At most `most` lines in one piece, as near to `line` as there are.
    [[nodiscard]] Lines nearest(int line, int most) const;

private:
    std::vector<Lines> m_parts;
};

} // namespace guoi::syntax
