#include "editor/places.hpp"

#include <algorithm>

namespace guoi::editor {

std::size_t moved(std::size_t place, const text::Change& change, Stick stick) {
    if (place < change.at) return place;
    if (place == change.at && (change.removed > 0 || stick == Stick::before)) return place;
    if (place >= change.at + change.removed) return place - change.removed + change.added;
    return stick == Stick::before ? change.at : change.at + change.added;
}

text::Position moved(text::Position place, const text::Change& change, Stick stick) {
    if (place < change.start) return place;
    if (place == change.start && (change.removed > 0 || stick == Stick::before)) return place;
    if (place < change.old_end) return stick == Stick::before ? change.start : change.new_end;
    if (place.line != change.old_end.line) return {place.line - change.old_end.line + change.new_end.line, place.column};
    return {change.new_end.line, place.column - change.old_end.column + change.new_end.column};
}

Moves::Moves(const std::vector<text::Edit>& edits) {
    m_stops.reserve(edits.size());
    for (const text::Edit& edit : edits) add(edit.at, edit.removed, edit.inserted.size());
}

void Moves::add(std::size_t at, std::size_t removed, std::size_t inserted) {
    // What lies between two edits only shifts.
    const std::size_t new_at = m_stops.empty() ? at : m_stops.back().new_at + m_stops.back().inserted + (at - m_stops.back().at - m_stops.back().removed);
    m_stops.push_back({at, removed, inserted, new_at});
}

std::size_t Moves::operator()(std::size_t place, Stick stick) const {
    const auto touches = [stick](const Stop& stop, std::size_t at) {
        return stop.at < at || (stop.at == at && stop.removed == 0 && stick == Stick::behind);
    };
    // The last edit that can move this place. Two edits at one place come with
    // the insertion first, so the search never skips one that counts.
    const auto after = std::partition_point(m_stops.begin(), m_stops.end(), [&](const Stop& stop) { return touches(stop, place); });
    if (after == m_stops.begin()) return place;
    const Stop& stop = *std::prev(after);
    if (place >= stop.at + stop.removed) return stop.new_at + stop.inserted + (place - stop.at - stop.removed);
    return stick == Stick::before ? stop.new_at : stop.new_at + stop.inserted;
}

std::vector<text::Edit> in_order(std::vector<text::Edit> edits, std::size_t size) {
    std::stable_sort(edits.begin(), edits.end(), [](const text::Edit& a, const text::Edit& b) {
        if (a.at != b.at) return a.at < b.at;
        return a.removed == 0 && b.removed > 0;
    });
    std::vector<text::Edit> out;
    out.reserve(edits.size());
    std::size_t end = 0;
    for (text::Edit& edit : edits) {
        // Edits can come from a language server: a wrong one is cut to what
        // makes sense, so the worst that happens is a wrong text, with undo.
        const std::size_t at = std::clamp(edit.at, end, std::max(end, size));
        const std::size_t last = std::min(edit.at + std::min(edit.removed, size), size);
        edit.removed = last > at ? last - at : 0;
        edit.at = at;
        end = at + edit.removed;
        if (edit.removed > 0 || !edit.inserted.empty()) out.push_back(std::move(edit));
    }
    return out;
}

} // namespace guoi::editor
