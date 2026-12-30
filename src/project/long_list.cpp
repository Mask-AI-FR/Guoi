#include "project/long_list.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::project {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;

namespace {

constexpr float kAround = 10; // rows built above and below the ones on screen

Element space(float height) { return div().h(px(height)).shrink(0).ignore_pointer(); }

} // namespace

Element LongList::build(Ui& ui, std::size_t count, const MakeRow& make_row) {
    const float height = m_box->h > 0 ? m_box->h : ui.height();
    const float all = static_cast<float>(count) * m_row;
    const float top = std::clamp(ui.scroll_offset(m_key), 0.0f, std::max(all - height, 0.0f));
    const auto first = static_cast<std::size_t>(std::max(std::floor(top / m_row) - kAround, 0.0f));
    const auto end = std::min(count, static_cast<std::size_t>(std::ceil((top + height) / m_row) + kAround));

    Element rows = look::scroll_area(m_key);
    rows.virtualized().virtual_row_height(m_row).virtual_overscan_rows(kAround - 2);
    if (first > 0) rows.child(space(static_cast<float>(first) * m_row));
    for (std::size_t i = first; i < end; ++i) rows.child(make_row(i));
    if (end < count) rows.child(space(static_cast<float>(count - end) * m_row));

    Element out = look::bar_beside(std::move(rows));
    out.on_layout([box = m_box](bamboo::Rect now) {
        const bool other = now.w != box->w || now.h != box->h;
        *box = now;
        if (other) platform::repaint(); // more rows may fit now, or more words in a row
    });
    return out;
}

void LongList::reveal(Ui& ui, std::size_t number, std::size_t count) const {
    const float height = m_box->h > 0 ? m_box->h : ui.height();
    const float most = std::max(static_cast<float>(count) * m_row - height, 0.0f);
    const float top = static_cast<float>(number) * m_row;
    const float now = ui.scroll_offset(m_key);
    if (top >= now && top + m_row <= now + height) return;
    // One row from the edge when it was near, in the middle when it was far.
    const bool near = top > now - 3 * m_row && top < now + height + 2 * m_row;
    const float wanted = !near ? top - (height - m_row) / 2 : top < now ? top - m_row : top + 2 * m_row - height;
    ui.set_scroll_offset(m_key, std::clamp(wanted, 0.0f, most));
}

void LongList::shift(Ui& ui, std::ptrdiff_t rows) const {
    if (rows != 0) ui.set_scroll_offset(m_key, std::max(ui.scroll_offset(m_key) + static_cast<float>(rows) * m_row, 0.0f));
}

std::size_t LongList::first_seen(Ui& ui) const { return static_cast<std::size_t>(std::ceil(std::max(ui.scroll_offset(m_key), 0.0f) / m_row)); }

std::size_t LongList::rows_per_page() const { return static_cast<std::size_t>(std::max(m_box->h / m_row - 1, 1.0f)); }

float LongList::top_of(Ui& ui, std::size_t number) const { return m_box->y + static_cast<float>(number) * m_row - ui.scroll_offset(m_key); }

std::optional<std::size_t> LongList::number_at(Ui& ui, float x, float y) const {
    if (!m_box->contains(x, y)) return std::nullopt;
    return static_cast<std::size_t>(std::max(y - m_box->y + ui.scroll_offset(m_key), 0.0f) / m_row);
}

} // namespace guoi::project
