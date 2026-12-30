#include "editor/document.hpp"

#include "editor/places.hpp"

#include <algorithm>
#include <utility>

namespace guoi::editor {

namespace {

// What one change adds to the history besides its own bytes: the block it is in,
// and the way there from the top of the tree.
constexpr std::size_t kCopied = 2500;

// A selection keeps covering the same words when text is put in next to it.
Cursor follow(const Cursor& cursor, const Moves& moves) {
    if (cursor.empty()) return {moves(cursor.head), moves(cursor.head)};
    const std::size_t from = moves(cursor.from(), Stick::behind);
    const std::size_t to = std::max(from, moves(cursor.to(), Stick::before));
    return cursor.head > cursor.anchor ? Cursor{from, to} : Cursor{to, from};
}

std::vector<Cursor> inside(std::vector<Cursor> cursors, std::size_t size) {
    for (Cursor& cursor : cursors) {
        cursor.anchor = std::min(cursor.anchor, size);
        cursor.head = std::min(cursor.head, size);
    }
    return merged(std::move(cursors));
}

std::vector<text::Change> backwards(const std::vector<text::Change>& changes) {
    std::vector<text::Change> out;
    out.reserve(changes.size());
    for (auto one = changes.rbegin(); one != changes.rend(); ++one) out.push_back({one->at, one->added, one->removed, one->start, one->new_end, one->old_end});
    return out;
}

// Letters typed one after the other, or taken away one after the other, are one
// change when they come back. False when `next` is something else.
bool goes_on(text::Change& last, const text::Change& next) {
    if (next.removed == 0 && next.at == last.at + last.added) {
        last.added += next.added;
        last.new_end = next.new_end;
        return true;
    }
    if (next.added > 0 || last.added > 0 || next.at + next.removed != last.at) return false;
    last.at = next.at;
    last.removed += next.removed;
    last.start = next.start;
    last.new_end = next.new_end;
    return true;
}

} // namespace

bool same_places(const std::vector<Cursor>& a, const std::vector<Cursor>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const Cursor& x, const Cursor& y) { return x.anchor == y.anchor && x.head == y.head; });
}

std::vector<Cursor> merged(std::vector<Cursor> cursors) {
    std::sort(cursors.begin(), cursors.end(), [](const Cursor& a, const Cursor& b) {
        return a.from() != b.from() ? a.from() < b.from() : a.to() < b.to();
    });
    std::vector<Cursor> out;
    for (const Cursor& next : cursors) {
        const bool touches = !out.empty() && (next.from() < out.back().to() ||
                                              (next.from() == out.back().to() && (next.empty() || out.back().empty())));
        if (!touches) {
            out.push_back(next);
            continue;
        }
        const bool forward = next.empty() ? out.back().head >= out.back().anchor : next.head >= next.anchor;
        const std::size_t from = out.back().from();
        const std::size_t to = std::max(out.back().to(), next.to());
        out.back() = forward ? Cursor{from, to, next.wanted_cell} : Cursor{to, from, next.wanted_cell};
    }
    return out;
}

Document::Document(text::Text text) : m_text(std::move(text)) {}

void Document::tell(const Changes& changes) const {
    if (changes.empty()) return;
    const auto listeners = m_listeners; // one of them may leave while it runs
    for (const auto& [id, listener] : listeners) listener(m_text, changes);
}

void Document::apply(std::vector<text::Edit> edits, std::vector<Cursor> after, bool join) {
    const Edited done = edited(m_text, std::move(edits));
    if (done.changes.empty()) return set_cursors(std::move(after));
    take(done, std::move(after), join);
    tell(done.changes);
}

bool Document::apply(const Edited& done) {
    if (!done.before.same_copy(m_text)) return false;
    if (done.changes.empty()) return true;
    take(done, {}, false);
    tell(done.changes);
    return true;
}

// The next step, with everything but telling the others.
void Document::take(const Edited& done, std::vector<Cursor> after, bool join) {
    if (after.empty()) {
        after = m_cursors;
        for (Cursor& cursor : after) cursor = follow(cursor, done.moves);
    }
    Step step{m_text, done.after, done.changes, m_cursors, inside(std::move(after), done.after.size())};
    m_text = done.after;
    m_cursors = step.cursors_after;
    ++m_version;
    m_redo.clear();
    remember(std::move(step), join);
}

void Document::remember(Step step, bool join) {
    step.id = m_next_id++;
    // A step that ends at the saved text stays as it is: undo must lead there.
    if (join && !m_undo.empty() && place_in_history() != m_saved) {
        Step last = std::move(m_undo.back());
        m_undo.pop_back();
        m_history_bytes -= last.bytes;
        step.before = std::move(last.before);
        step.cursors_before = std::move(last.cursors_before);
        const bool one = last.changes.size() == 1 && step.changes.size() == 1 && goes_on(last.changes.front(), step.changes.front());
        if (!one) last.changes.insert(last.changes.end(), step.changes.begin(), step.changes.end());
        step.changes = std::move(last.changes);
    }
    step.bytes = sizeof(Step) + (step.cursors_before.size() + step.cursors_after.size()) * sizeof(Cursor);
    for (const text::Change& change : step.changes) step.bytes += sizeof(change) + change.removed + change.added + kCopied;
    m_history_bytes += step.bytes;
    m_undo.push_back(std::move(step));
    forget_oldest();
}

void Document::forget_oldest() {
    while (m_history_bytes > m_history_limit && m_undo.size() > 1) {
        m_history_bytes -= m_undo.front().bytes;
        m_oldest = m_undo.front().id;
        m_undo.pop_front();
    }
}

void Document::replace_all(const text::Text& text) {
    const Edited done = difference(m_text, text);
    if (!done.changes.empty()) {
        // A caret inside what is different keeps its line and column.
        const text::Change& change = done.changes.front();
        const auto kept = [&](std::size_t place) {
            const bool different = place > change.at && place < change.at + change.removed;
            return different ? done.after.offset(m_text.position(place)) : done.moves(place);
        };
        std::vector<Cursor> after = m_cursors;
        for (Cursor& cursor : after) cursor = {kept(cursor.anchor), kept(cursor.head)};
        take(done, std::move(after), false);
    }
    mark_saved();
    tell(done.changes);
}

void Document::go_to(const text::Text& text, const std::vector<Cursor>& cursors, const Changes& changes) {
    m_text = text;
    m_cursors = cursors;
    ++m_version;
    tell(changes);
}

bool Document::undo() {
    if (m_undo.empty()) return false;
    const Step step = m_undo.back();
    m_undo.pop_back();
    m_history_bytes -= step.bytes;
    m_redo.push_back(step);
    go_to(step.before, step.cursors_before, backwards(step.changes));
    return true;
}

bool Document::redo() {
    if (m_redo.empty()) return false;
    const Step step = m_redo.back();
    m_redo.pop_back();
    m_history_bytes += step.bytes;
    m_undo.push_back(step);
    go_to(step.after, step.cursors_after, step.changes);
    return true;
}

void Document::set_cursors(std::vector<Cursor> cursors) {
    if (!cursors.empty()) m_cursors = inside(std::move(cursors), m_text.size());
}

int Document::listen(Listener listener) {
    m_listeners.emplace_back(m_next_listener, std::move(listener));
    return m_next_listener++;
}

void Document::forget(int listener) {
    std::erase_if(m_listeners, [listener](const auto& entry) { return entry.first == listener; });
}

} // namespace guoi::editor
