#include "editor/marks.hpp"

#include "editor/places.hpp"

#include <algorithm>

namespace guoi::editor {

void Marks::set(std::vector<Mark> marks) {
    for (Mark& mark : marks) {
        if (mark.range.end < mark.range.start) std::swap(mark.range.start, mark.range.end);
    }
    std::stable_sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.range.start < b.range.start; });
    m_marks = std::move(marks);
}

void Marks::follow(const std::vector<text::Change>& changes) {
    for (Mark& mark : m_marks) {
        for (const text::Change& change : changes) {
            // Nothing above the change moves, and most marks are there or below it.
            if (mark.range.end < change.start) continue;
            mark.range.start = moved(mark.range.start, change, Stick::behind);
            mark.range.end = std::max(mark.range.start, moved(mark.range.end, change, Stick::before));
        }
    }
}

} // namespace guoi::editor
