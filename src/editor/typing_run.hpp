// Decides what one Ctrl+Z takes back: a typed word with the space after it, or
// what a few Backspaces in a row removed.
#pragma once

#include "editor/document.hpp"

#include <vector>

namespace guoi::editor {

class TypingRun {
public:
    enum class Kind { none, letters, spaces, removal };

    // True when this belongs to the step before: the same kind of typing, at
    // the same place, less than a second later (`now` in seconds).
    [[nodiscard]] bool goes_on(Kind kind, const Document& document, double now) const;
    // Call after the change.
    void note(Kind kind, const Document& document, double now);
    void stop() { m_kind = Kind::none; }

private:
    Kind m_kind = Kind::none;
    double m_time = 0;
    std::uint64_t m_version = 0;
    std::vector<Cursor> m_cursors;
};

} // namespace guoi::editor
