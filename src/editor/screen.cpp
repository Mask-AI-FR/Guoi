#include "editor/screen.hpp"

#include "look/tokens.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace guoi::editor {

namespace {
// Ascent plus descent of the code font, in parts of the letter size.
constexpr float kLetterHeight = 1.25f;
} // namespace

Sizes sizes_for(float font_size, int line_count) {
    Sizes out;
    const float scale = font_size / 12.5f;
    out.font = font_size;
    out.row = std::round(font_size * 1.6f);
    out.cell = bamboo::txt::api::measure("M", font_size, 0, look::kCodeFont, bamboo::FontWeight::Regular).width;
    if (out.cell <= 0) out.cell = font_size * 0.6f;
    const auto digits = static_cast<float>(std::to_string(line_count).size());
    out.numbers = std::round(std::max(34 * scale, digits * out.cell + 6 * scale));
    out.bar = out.numbers + 8;
    out.text = out.numbers + 22;
    out.lift = std::round((out.row - font_size * kLetterHeight) / 2);
    return out;
}

Screen::Screen(const Layout& layout, std::string scroll_key) : m_layout(layout), m_scroll_key(std::move(scroll_key)) {}

void Screen::measure(bamboo::Ui& ui, float font_size) {
    m_ui = &ui;
    const float cell = m_sizes.cell;
    m_sizes = sizes_for(font_size, m_layout.text().line_count());
    m_left = std::round(m_left / cell * m_sizes.cell); // the same letters stay at the left edge
}

bool Screen::set_area(bamboo::Rect area, text::Position caret) {
    if (area.x == m_area.x && area.y == m_area.y && area.w == m_area.w && area.h == m_area.h) return false;
    const bool caret_seen = m_area.h > 0 && sees(caret);
    m_area = area;
    if (caret_seen) keep_seen(caret);
    return true;
}

float Screen::height() const {
    if (m_area.h > 0) return m_area.h;
    return m_ui ? m_ui->height() : 0; // before the first layout: enough to fill the window
}

int Screen::cells_across() const {
    const float width = m_area.w > 0 ? m_area.w : (m_ui ? m_ui->width() : 800);
    return std::max(static_cast<int>((width - m_sizes.text - 16) / m_sizes.cell), 10);
}

// A long text can be scrolled until its last lines are in the upper half, so
// nobody has to work at the bottom edge of the window.
float Screen::content_height() const {
    if (fits()) return height() + std::max(m_room, m_stays);
    return top_of(m_layout.rows()) + 10 + std::floor(height() * 0.6f);
}

bool Screen::fits() const { return top_of(m_layout.rows()) + 10 - m_room <= height(); }

bool Screen::all_seen() const { return fits() && m_stays <= m_room; }

void Screen::set_room_above(float room) {
    if (room == m_room) return;
    m_wanted_top = std::max(scroll_y() + room - m_room, 0.0f);
    if (m_stays > 0) m_stays = *m_wanted_top;
    m_room = room;
}

float Screen::scroll_y() const {
    if (m_wanted_top) return *m_wanted_top;
    return m_ui ? m_ui->scroll_offset(m_scroll_key) : 0;
}

float Screen::widest_x() const {
    if (m_layout.width() > 0) return 0;
    const float room = m_area.w - m_sizes.text;
    const float text = static_cast<float>(m_widest + 4) * m_sizes.cell; // the caret at the end needs some air
    return std::max(text - room, m_left); // the longest line may have got shorter since
}

void Screen::scroll_x_to(float left) { m_left = std::round(std::clamp(left, 0.0f, widest_x())); }

int Screen::first_row() const { return std::clamp(static_cast<int>((scroll_y() - top_of(0)) / m_sizes.row), 0, std::max(m_layout.rows() - 1, 0)); }

int Screen::top_row() const { return std::clamp(row_at(m_sizes.row / 2), 0, std::max(m_layout.rows() - 1, 0)); }

int Screen::last_row() const {
    const int row = static_cast<int>((scroll_y() + height() - top_of(0)) / m_sizes.row);
    return std::clamp(row, 0, std::max(m_layout.rows() - 1, 0));
}

std::pair<int, int> Screen::drawn_rows() const {
    return {std::max(first_row() - kSpareRows, 0), std::min(last_row() + kSpareRows + 1, m_layout.rows())};
}

int Screen::row_at(float y) const { return static_cast<int>(std::floor((y + scroll_y() - top_of(0)) / m_sizes.row)); }

text::Position Screen::place_at(float x, float y) const {
    const int row = std::max(row_at(y), 0);
    return m_layout.place(row, (x - m_sizes.text + m_left) / m_sizes.cell);
}

bamboo::Rect Screen::rect_of(text::Position place) const {
    const Layout::Spot spot = m_layout.spot(place);
    return {m_sizes.text + static_cast<float>(spot.cell) * m_sizes.cell - m_left, top_of(spot.row) - scroll_y(), m_sizes.cell, m_sizes.row};
}

void Screen::stop_gliding() {
    if (m_ui) m_ui->set_scroll_offset(m_scroll_key, m_ui->scroll_offset(m_scroll_key));
}

void Screen::reveal(text::Position place, Reveal how) {
    if (how != Reveal::none) m_wish = Wish{place, how};
}

std::optional<Screen::Held> Screen::hold(text::Position place) const {
    if (scroll_y() <= top_of(0)) return std::nullopt;
    return Held{place, top_of(m_layout.spot(place).row) - scroll_y()};
}

std::optional<Screen::Held> Screen::hold_top() const {
    const Layout::Row row = m_layout.row(top_row());
    return hold({row.line, row.from});
}

void Screen::put_back(const Held& held) {
    // Of a part that was folded meanwhile only the first line is left. It is all
    // there is to see of it, so it must not be cut at the top.
    const float y = m_layout.folding().hides(held.place.line) ? std::max(held.y, 0.0f) : held.y;
    const float wanted = std::max(top_of(m_layout.spot(held.place).row) - y, 0.0f);
    if (std::abs(wanted - scroll_y()) >= 1) m_wanted_top = wanted;
}

bool Screen::sees(text::Position place) const {
    const float top = top_of(m_layout.spot(place).row);
    return top + m_sizes.row > scroll_y() && top < scroll_y() + height();
}

void Screen::keep_seen(text::Position place) {
    if (!m_wish && !sees(place)) m_wanted_top = top_for({place, Reveal::nearest});
}

float Screen::top_for(const Wish& wish) const {
    const float row_top = top_of(m_layout.spot(wish.place).row);
    const float now = scroll_y();
    if (wish.how == Reveal::top) return row_top - kTop;
    const bool seen = row_top >= now + m_room && row_top + m_sizes.row <= now + height();
    if (wish.how == Reveal::middle) return seen ? now : row_top - (height() - m_sizes.row) / 2;
    const float spare = wish.how == Reveal::nearest ? std::min(m_sizes.row, height() / 4) : 0;
    if (row_top - spare < now) return row_top - spare;
    return std::max(now, row_top + m_sizes.row + spare - height());
}

float Screen::left_for(const Wish& wish) const {
    if (m_layout.width() > 0) return 0;
    const float x = static_cast<float>(m_layout.spot(wish.place).cell) * m_sizes.cell;
    const float room = m_area.w - m_sizes.text;
    if (room <= 0) return m_left;
    if (x < m_left) return std::max(x - 4 * m_sizes.cell, 0.0f);
    return std::max(m_left, x - room + 4 * m_sizes.cell);
}

void Screen::settle() {
    if (m_wish && m_area.h > 0) {
        const Wish wish = *std::exchange(m_wish, std::nullopt);
        const float now = scroll_y();
        m_wanted_top = top_for(wish);
        // Who deletes lines until the text fits goes on where they are: it does
        // not jump to its start.
        m_stays = fits() ? std::min(now, *m_wanted_top) : 0;
        m_left = std::round(left_for(wish));
    }
    settle_top();
    settle_left();
}

void Screen::settle_top() {
    if (!m_ui) return;
    // The text may be shorter now, or the window higher.
    const float most = std::floor(std::max(content_height() - height(), 0.0f));
    const bool beyond = scroll_y() >= most + 1;
    if (m_wanted_top || beyond) m_ui->set_scroll_offset(m_scroll_key, std::round(std::clamp(scroll_y(), 0.0f, most)));
    m_wanted_top.reset();
}

void Screen::settle_left() {
    if (!std::exchange(m_widest_known, true)) m_widest = 0;
    const auto [first, end] = drawn_rows();
    for (int row = first; row < end; ++row) m_widest = std::max(m_widest, m_layout.line(m_layout.row(row).line).cells());
    // The long line that was scrolled to may be gone, or go on below now. As long
    // as something of the text is seen here, it stays where it is.
    const bool some_seen = static_cast<float>(m_widest) * m_sizes.cell > m_left;
    if (!some_seen || m_layout.width() > 0) m_left = 0;
}

} // namespace guoi::editor
