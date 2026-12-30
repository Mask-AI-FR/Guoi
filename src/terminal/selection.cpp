#include "terminal/selection.hpp"

#include <algorithm>
#include <string_view>

namespace guoi::terminal {

namespace {

char32_t sign_at(const Line& row, int cell) {
    return cell >= 0 && cell < static_cast<int>(row.cells.size()) ? row.cells[static_cast<std::size_t>(cell)] : U'\0';
}

// A path, an address or an option is one word: people double-click to copy it.
bool belongs_to_word(char32_t sign) {
    if (sign == kSecondHalf) return true;
    if (sign <= U' ' || sign == 0xA0) return false;
    if (sign >= 0x2500 && sign <= 0x259F) return false; // lines of a table
    constexpr std::u32string_view kEnds = U"\"'`()[]{}<>|;,*$&«»“”‘’…";
    return kEnds.find(sign) == std::u32string_view::npos;
}

// "main.py:12:" is about main.py:12.
bool only_ends_a_word(char32_t sign) { return sign == U'.' || sign == U':' || sign == U'!' || sign == U'?'; }

std::int64_t first_row_of(const Screen& screen, std::int64_t row) {
    while (row > screen.first_row() && screen.row(row).continues) --row;
    return row;
}

std::int64_t last_row_of(const Screen& screen, std::int64_t row) {
    while (row + 1 < screen.end_row() && screen.row(row + 1).continues) ++row;
    return row;
}

// Walks over the cells of one long line, from row to row.
class Walk {
public:
    Walk(const Screen& screen, Place place) : m_screen(screen), m_place(place), m_row(screen.row(place.row)) {}

    [[nodiscard]] Place place() const { return m_place; }
    [[nodiscard]] char32_t sign() const { return sign_at(m_row, m_place.cell); }
    // False at the end of the line; then it stays where it is.
    bool step(int by) {
        Place next{m_place.row, m_place.cell + by};
        if (next.cell < 0) {
            if (!m_row.continues || m_place.row == m_screen.first_row()) return false;
            next = {m_place.row - 1, m_screen.size().columns - 1};
        } else if (next.cell >= m_screen.size().columns) {
            next = {m_place.row + 1, 0};
            if (next.row >= m_screen.end_row() || !m_screen.row(next.row).continues) return false;
        }
        if (next.row != m_place.row) m_row = m_screen.row(next.row);
        m_place = next;
        return true;
    }

private:
    const Screen& m_screen;
    Place m_place;
    Line m_row;
};

// The last cell in one direction whose sign still belongs.
template <class Belongs>
Place end_of(const Screen& screen, Place place, int by, Belongs belongs) {
    Walk walk(screen, place);
    Place last = place;
    while (walk.step(by) && belongs(walk.sign())) last = walk.place();
    return last;
}

// Never through the middle of a wide sign.
Place outside_of_sign(const Screen& screen, Place place, int by) {
    if (sign_at(screen.row(place.row), place.cell) == kSecondHalf) place.cell += by;
    return place;
}

Range between(Place a, Place b) { return a < b ? Range{a, b} : Range{b, a}; }

} // namespace

Range word_at(const Screen& screen, Place place) {
    const char32_t sign = Walk(screen, place).sign();
    if (!belongs_to_word(sign)) {
        const Place alone = outside_of_sign(screen, {place.row, place.cell + 1}, 1);
        return sign > U' ' ? Range{place, alone} : Range{place, place}; // nobody wants to select one space
    }
    Range out{end_of(screen, place, -1, belongs_to_word), end_of(screen, place, 1, belongs_to_word)};
    Walk back(screen, out.to);
    while (out.to != place && only_ends_a_word(back.sign()) && back.step(-1)) out.to = back.place();
    ++out.to.cell;
    return out;
}

Range line_at(const Screen& screen, Place place) {
    return {{first_row_of(screen, place.row), 0}, {last_row_of(screen, place.row), screen.size().columns}};
}

std::string words_in(const Screen& screen, const Range& range) {
    std::string out;
    const std::int64_t first = std::max(range.from.row, screen.first_row());
    const std::int64_t last = std::min(range.to.row, screen.end_row() - 1);
    if (range.empty() || first > last) return out;
    Line row = screen.row(first);
    for (std::int64_t number = first; number <= last; ++number) {
        Line next = number < last ? screen.row(number + 1) : Line{};
        const int from = number == range.from.row ? range.from.cell : 0;
        const int to = number == range.to.row ? range.to.cell : screen.size().columns;
        out += next.continues ? whole_text_of(row, from, to) : text_of(row, from, to);
        if (number < last && !next.continues) out += '\n';
        row = std::move(next);
    }
    return out;
}

void Selection::begin(const Screen& screen, Place place, Step step) {
    m_step = step;
    m_first = {place, place};
    if (step == Step::signs) m_first.from = m_first.to = outside_of_sign(screen, place, -1);
    if (step == Step::words) m_first = word_at(screen, place);
    if (step == Step::lines) m_first = line_at(screen, place);
    m_range = m_first;
    remember(screen);
}

void Selection::drag_to(const Screen& screen, Place place) {
    if (m_step == Step::signs) {
        const Place anchor = m_first.from;
        m_range = between(anchor, outside_of_sign(screen, place, place < anchor ? -1 : 1));
    } else {
        const Range now = m_step == Step::words ? word_at(screen, place) : line_at(screen, place);
        m_range = {std::min(m_first.from, now.from), std::max(m_first.to, now.to)};
    }
    remember(screen);
}

void Selection::extend_to(const Screen& screen, Place place) {
    if (m_range.empty()) return begin(screen, place, Step::signs);
    m_step = Step::signs;
    // The end that is nearer to the pointer moves.
    const Place anchor = place < m_range.from ? m_range.to : m_range.from;
    m_first = {anchor, anchor};
    drag_to(screen, place);
}

void Selection::select(const Screen& screen, const Range& range) {
    m_step = Step::signs;
    m_first = {range.from, range.from};
    m_range = range;
    remember(screen);
}

// Rows above the screen never change again, so only the others are compared.
void Selection::remember(const Screen& screen) {
    m_open = m_range;
    m_open.from = std::max(m_open.from, Place{screen.screen_row(), 0});
    m_words = words_in(screen, m_open);
    m_seen = screen.changes();
}

void Selection::check(const Screen& screen) {
    if (empty() || screen.changes() == m_seen) return;
    m_seen = screen.changes();
    if (words_in(screen, m_open) != m_words) clear();
}

} // namespace guoi::terminal
