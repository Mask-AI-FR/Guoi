#include "editor/eyes.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace guoi::test {

namespace {

// The cells before a place, only where every letter is one cell. The letter
// behind the caret counts too: it may be a sign that joins the one before it.
std::optional<int> cells(const text::Text& text, text::Position place) {
    const std::string line = text.line(place.line).substr(0, static_cast<std::size_t>(place.column) + 1);
    const bool plain = std::all_of(line.begin(), line.end(), [](char letter) { return letter >= ' ' && letter <= '~'; });
    return plain ? std::optional(place.column) : std::nullopt;
}

} // namespace

Eyes::Eyes(Hands& hands, const editor::Options& options)
    : m_hands(hands), m_sizes(editor::sizes_for(options.font_size, hands.document.text().line_count())), m_before(look(options)) {}

std::string Eyes::trouble() {
    // A snippet can have the same name in several places, each with its caret.
    if (!m_before || m_hands.document.cursors().size() != 1) return "";
    const std::optional<bamboo::Rect> now = m_hands.caret_box();
    const auto lines = static_cast<float>(m_hands.view.caret().line - m_before->place.line);
    if (!inside(m_before->box.y + lines * m_sizes.row)) return ""; // near an edge scrolling is right
    const std::string jumped = now && !at_the_end() ? up_or_down(*now, lines) : "";
    return jumped.empty() ? sideways(now) : jumped;
}

std::optional<Eyes::Seen> Eyes::look(const editor::Options& options) {
    const std::vector<editor::Cursor>& cursors = m_hands.document.cursors();
    const std::optional<bamboo::Rect> box = m_hands.caret_box();
    if (options.wrap || cursors.size() != 1 || !cursors.front().empty()) return std::nullopt;
    if (!box || !inside(box->y)) return std::nullopt;
    return Seen{m_hands.document.text(), m_hands.view.caret(), *box};
}

bool Eyes::inside(float y) const { return y >= 2 * m_sizes.row && y <= m_hands.area().h - 3 * m_sizes.row; }

// Scrolled to its end, a text that gets shorter comes down, as a page does. One
// that fits into the window has no such end and must not move.
bool Eyes::at_the_end() const { return m_hands.scroll_end() > 0 && m_hands.scrolled() >= m_hands.scroll_end() - 1; }

std::string Eyes::up_or_down(const bamboo::Rect& now, float lines) const {
    const float rows = (now.y - m_before->box.y) / m_sizes.row;
    // Folded lines between the two places take no room.
    const float least = lines == 0 ? 0 : std::copysign(1.0f, lines);
    const auto [from, to] = std::minmax(least, lines);
    if (rows > from - 0.02f && rows < to + 0.02f) return "";
    return "the text jumped up or down, the caret moved " + std::to_string(rows) + " rows for " + std::to_string(lines) + " lines";
}

std::string Eyes::sideways(const std::optional<bamboo::Rect>& now) const {
    const std::optional<int> before = cells(m_before->text, m_before->place);
    const std::optional<int> after = cells(m_hands.document.text(), m_hands.view.caret());
    if (!before || !after) return "";
    const float x = m_before->box.x + static_cast<float>(*after - *before) * m_sizes.cell;
    if (x < m_sizes.text + 4 * m_sizes.cell || x > m_hands.area().w - 6 * m_sizes.cell) return ""; // near an edge
    if (!now) return "the caret went out of sight";
    if (std::abs(now->x - x) <= 1.5f) return "";
    return "the text jumped sideways, the caret is at " + std::to_string(now->x) + " instead of " + std::to_string(x);
}

} // namespace guoi::test
