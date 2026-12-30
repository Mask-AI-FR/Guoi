#include "terminal/history.hpp"

#include <algorithm>
#include <iterator>
#include <span>
#include <utility>

namespace guoi::terminal {

void History::add(Line row) {
    row.cells.shrink_to_fit();
    row.spans.shrink_to_fit();
    m_rows.push_back(std::move(row));
    if (static_cast<int>(m_rows.size()) <= m_most) return;
    m_rows.pop_front();
    ++m_first;
}

std::optional<Line> History::take() {
    if (m_rows.empty()) return std::nullopt;
    Line out = std::move(m_rows.back());
    m_rows.pop_back();
    return out;
}

void History::clear() {
    m_first = end();
    m_rows.clear();
}

std::int64_t History::set_columns(int before, int now, std::int64_t follow) {
    std::deque<Line> kept = std::exchange(m_rows, {});
    std::vector<Line> old(std::make_move_iterator(kept.begin()), std::make_move_iterator(kept.end()));
    const std::size_t followed = static_cast<std::size_t>(std::max<std::int64_t>(follow - m_first, 0));
    std::int64_t out = follow - static_cast<std::int64_t>(old.size()); // below the history: moves with its end
    const std::int64_t first = m_first;
    for (std::size_t i = 0; i < old.size();) {
        std::size_t next = i + 1;
        while (next < old.size() && old[next].continues) ++next;
        const std::int64_t place = first + static_cast<std::int64_t>(m_rows.size());
        if (followed >= i && followed < next) out = place;
        if (next == i + 1 && static_cast<int>(old[i].cells.size()) <= now) {
            m_rows.push_back(std::move(old[i])); // nearly all rows: nothing to do
        } else {
            for (Line& row : broken(joined(std::span(old).subspan(i, next - i), before), now)) m_rows.push_back(std::move(row));
        }
        i = next;
    }
    if (followed >= old.size()) out += static_cast<std::int64_t>(m_rows.size());
    while (static_cast<int>(m_rows.size()) > m_most) {
        m_rows.pop_front();
        ++m_first;
    }
    return std::max(out, m_first);
}

} // namespace guoi::terminal
