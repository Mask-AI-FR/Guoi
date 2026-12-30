// One change made at many cursors, and where each of them ends up after it.
#pragma once

#include "editor/pane.hpp"

#include <string>
#include <vector>

namespace guoi::editor {

// Cursors must come in the order of the text. Where the text of two cursors
// overlaps, the later one takes what is left.
class Batch {
public:
    // Replaces text at one cursor, which ends up behind what was put in.
    void put(std::size_t at, std::size_t removed, std::string inserted);
    // The same, with the cursor inside what was put in, counted from its start.
    void put(std::size_t at, std::size_t removed, std::string inserted, std::size_t anchor, std::size_t head);
    // Nothing happens at this one; it only moves along.
    void stay(const Cursor& cursor);

    void run(Pane& pane, TypingRun::Kind kind = TypingRun::Kind::none);

private:
    std::vector<text::Edit> m_edits;
    std::vector<Cursor> m_after;
    std::size_t m_end = 0; // of the text used by the cursors before
    std::size_t m_added = 0;
    std::size_t m_removed = 0;
};

} // namespace guoi::editor
