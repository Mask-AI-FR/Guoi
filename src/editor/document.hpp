// The text of one open file, with undo. It knows nothing about the screen.
#pragma once

#include "editor/edited.hpp"
#include "text/text.hpp"

#include <cstdint>
#include <deque>
#include <functional>
#include <string_view>
#include <vector>

namespace guoi::editor {

// One cursor: where the selection started, and where the caret is. Bytes.
struct Cursor {
    std::size_t anchor = 0;
    std::size_t head = 0;
    int wanted_cell = -1; // the column to return to when moving through short lines
    [[nodiscard]] std::size_t from() const { return anchor < head ? anchor : head; }
    [[nodiscard]] std::size_t to() const { return anchor < head ? head : anchor; }
    [[nodiscard]] bool empty() const { return anchor == head; }
    friend bool operator==(const Cursor&, const Cursor&) = default;
};

// In the order of the text; those that touch each other become one.
[[nodiscard]] std::vector<Cursor> merged(std::vector<Cursor> cursors);
// The same carets and selections, whatever column they want to return to.
[[nodiscard]] bool same_places(const std::vector<Cursor>& a, const std::vector<Cursor>& b);

class Document {
public:
    explicit Document(text::Text text = {});

    [[nodiscard]] const text::Text& text() const { return m_text; }
    // Goes up with every change, undo included.
    [[nodiscard]] std::uint64_t version() const { return m_version; }

    // True when the text differs from what is on disk. Undo back to the saved
    // text counts as saved again.
    [[nodiscard]] bool unsaved() const { return place_in_history() != m_saved; }
    void mark_saved() { m_saved = place_in_history(); }

    // One undo step. The edits speak about the text as it is now, do not
    // overlap, and may come in any order. `after` is where the cursors end up;
    // empty moves them along with the text. `join` adds to the step before,
    // which is how a typed word becomes one step.
    void apply(std::vector<text::Edit> edits, std::vector<Cursor> after = {}, bool join = false);
    // One step that was worked out before, on a helper thread. False when the
    // text is another one by now: then nothing happens.
    bool apply(const Edited& done);
    // A new text from disk. Can be undone, and counts as saved. Only what is
    // different changes, and the cursors keep their line and column.
    void replace_all(const text::Text& text);
    bool undo();
    bool redo();

    [[nodiscard]] const std::vector<Cursor>& cursors() const { return m_cursors; } // never empty, in order
    // Places outside the text are moved to its end, cursors that touch become one.
    void set_cursors(std::vector<Cursor> cursors);

    // `changes` in the order they happened; each speaks about the text the one
    // before it left. Listeners run last: they see the cursors, the history and
    // unsaved() as they are after the change.
    using Listener = std::function<void(const text::Text& now, const std::vector<text::Change>& changes)>;
    int listen(Listener listener);
    void forget(int listener);

    // How much the history may keep; the oldest steps go first.
    static constexpr std::size_t kHistoryBytes = 64u << 20;
    void limit_history(std::size_t bytes) { m_history_limit = bytes; }

private:
    using Changes = std::vector<text::Change>;
    // Both texts share all that is the same, so a step takes a few kilobytes,
    // and going back takes no time, however much it changed.
    struct Step {
        text::Text before;
        text::Text after;
        Changes changes;
        std::vector<Cursor> cursors_before;
        std::vector<Cursor> cursors_after;
        std::uint64_t id = 0; // names the text this step leads to
        std::size_t bytes = 0;
    };
    [[nodiscard]] std::uint64_t place_in_history() const { return m_undo.empty() ? m_oldest : m_undo.back().id; }
    void take(const Edited& done, std::vector<Cursor> after, bool join);
    void go_to(const text::Text& text, const std::vector<Cursor>& cursors, const Changes& changes);
    void tell(const Changes& changes) const;
    void remember(Step step, bool join);
    void forget_oldest();

    text::Text m_text;
    std::uint64_t m_version = 1;
    std::vector<Cursor> m_cursors = {Cursor{}};
    std::deque<Step> m_undo;
    std::vector<Step> m_redo;
    std::uint64_t m_next_id = 1;
    std::uint64_t m_oldest = 0; // the id of the text before the first step
    std::uint64_t m_saved = 0;
    std::size_t m_history_bytes = 0; // of m_undo
    std::size_t m_history_limit = kHistoryBytes;
    std::vector<std::pair<int, Listener>> m_listeners;
    int m_next_listener = 1;
};

} // namespace guoi::editor
