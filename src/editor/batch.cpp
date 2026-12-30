#include "editor/batch.hpp"

#include <algorithm>

namespace guoi::editor {

void Batch::put(std::size_t at, std::size_t removed, std::string inserted) {
    const std::size_t end = inserted.size();
    put(at, removed, std::move(inserted), {end, end});
}

void Batch::put(std::size_t at, std::size_t removed, std::string inserted, const Cursor& inside) {
    const std::size_t end = std::max(at + removed, m_end);
    at = std::max(at, m_end);
    removed = end - at;
    const std::size_t start = at + m_added - m_removed;
    m_after.push_back({start + std::min(inside.anchor, inserted.size()), start + std::min(inside.head, inserted.size())});
    m_added += inserted.size();
    m_removed += removed;
    m_end = end;
    if (removed > 0 || !inserted.empty()) m_edits.push_back({at, removed, std::move(inserted)});
}

void Batch::stay(const Cursor& cursor) {
    const auto now = [this](std::size_t place) { return std::max(place, m_end) + m_added - m_removed; };
    m_after.push_back({now(cursor.anchor), now(cursor.head), cursor.wanted_cell});
}

void Batch::run(Pane& pane, TypingRun::Kind kind) { pane.change(std::move(m_edits), std::move(m_after), kind); }

} // namespace guoi::editor
