// The places of a snippet while somebody fills them in: they grow with what is
// typed into them, and Tab goes from one to the next.
#pragma once

#include "editor/document.hpp"
#include "editor/snippet.hpp"

#include <vector>

namespace guoi::editor {

class SnippetRun {
public:
    // `places` in the whole text, in its order. Starts at the lowest number.
    void start(std::vector<SnippetPlace> places);
    void stop() { m_places.clear(); }
    [[nodiscard]] bool active() const { return !m_places.empty(); }
    [[nodiscard]] const std::vector<SnippetPlace>& places() const { return m_places; }

    void follow(const std::vector<text::Change>& changes);
    // A caret that leaves all places ends the visit.
    void check(const std::vector<Cursor>& cursors);
    // All places are at one point: what undo leaves of a snippet it took away.
    [[nodiscard]] bool collapsed() const;

    // The carets of the current places, then of the next number or the one
    // before. Reaching the last one ends the visit. Empty when there is none.
    [[nodiscard]] std::vector<Cursor> here() const;
    [[nodiscard]] std::vector<Cursor> step(bool back);

private:
    void follow(const text::Change& change);
    [[nodiscard]] bool all_inside(const std::vector<Cursor>& cursors, int number) const;

    std::vector<SnippetPlace> m_places;
    int m_number = 0; // of the places the carets are in
};

} // namespace guoi::editor
