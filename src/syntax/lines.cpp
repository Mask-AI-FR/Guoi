#include "syntax/lines.hpp"

#include <algorithm>
#include <utility>

namespace guoi::syntax {

Lines common(Lines a, Lines b) { return {std::max(a.first, b.first), std::min(a.last, b.last)}; }

int moved(int line, const text::Change& change) {
    if (line <= change.start.line) return line;
    if (line >= change.old_end.line) return line + change.new_end.line - change.old_end.line;
    return change.start.line;
}

void LineSet::add(Lines lines) {
    if (lines.empty()) return;
    // The parts that touch the new one become one with it.
    const auto first = std::ranges::lower_bound(m_parts, lines.first, {}, &Lines::last);
    auto last = first;
    for (; last != m_parts.end() && last->first <= lines.last; ++last) {
        lines.first = std::min(lines.first, last->first);
        lines.last = std::max(lines.last, last->last);
    }
    m_parts.insert(m_parts.erase(first, last), lines);
}

void LineSet::add(const LineSet& other) {
    for (const Lines& part : other.m_parts) add(part);
}

void LineSet::remove(Lines lines) {
    if (lines.empty()) return;
    std::vector<Lines> left;
    for (const Lines& part : m_parts) {
        const Lines before{part.first, std::min(part.last, lines.first)};
        const Lines behind{std::max(part.first, lines.last), part.last};
        if (!before.empty()) left.push_back(before);
        if (!behind.empty()) left.push_back(behind);
    }
    m_parts = std::move(left);
}

void LineSet::move(const text::Change& change) {
    LineSet out;
    // `last` is behind the part, so the last line itself is what moves.
    for (const Lines& part : m_parts) out.add({moved(part.first, change), moved(part.last - 1, change) + 1});
    *this = std::move(out);
}

LineSet LineSet::inside(Lines lines) const {
    LineSet out;
    for (const Lines& part : m_parts) out.add(common(part, lines));
    return out;
}

Lines LineSet::nearest(int line, int most) const {
    Lines best;
    int best_distance = 0;
    for (const Lines& part : m_parts) {
        const int distance = line < part.first ? part.first - line : std::max(line - part.last + 1, 0);
        if (!best.empty() && distance >= best_distance) continue;
        best = part;
        best_distance = distance;
    }
    if (best.count() <= most) return best;
    const int first = std::clamp(line - most / 4, best.first, best.last - most);
    return {first, first + most};
}

} // namespace guoi::syntax
