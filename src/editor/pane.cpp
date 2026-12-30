#include "editor/pane.hpp"

#include "editor/places.hpp"
#include "platform/tasks.hpp"

#include <bamboo/core/window_extras.hpp>

#include <chrono>
#include <optional>

namespace guoi::editor {

Pane::Pane(View& view, const std::string& name, Document& text, syntax::Syntax& colours)
    : owner(view), key(name + "/code"), frame_key(name), document(text), syntax(colours), layout(text.text()), screen(layout, name + "/scroll") {
    m_listener = document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) { follow(now, changes); });
}

Pane::~Pane() { document.forget(m_listener); }

double Pane::now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool Pane::focused() const { return ui && (ui->surface_focused(key) || ui->surface_focused(frame_key)); }

void Pane::take_keyboard() {
    wants_focus = true;
    // People type on without looking. What comes before the next build would
    // still go to whoever has the keyboard now, such as the find bar.
    if (ui) bamboo::hold_typing(*ui);
    platform::repaint();
}

void Pane::act(const std::function<void()>& action, Screen::Reveal reveal) {
    const std::uint64_t version = document.version();
    const std::vector<Cursor> cursors = document.cursors();
    ++m_acting;
    action();
    --m_acting;
    platform::repaint();
    if (version == document.version() && same_places(cursors, document.cursors())) return;
    snippet.check(document.cursors());
    resting.stop(*this);
    screen.stop_gliding();
    if (!layout.folding().empty()) {
        const std::optional<Screen::Held> top = screen.hold_top();
        for (const Cursor& cursor : document.cursors()) layout.reveal(text().line_at(cursor.head));
        if (top) screen.put_back(*top);
    }
    screen.reveal(caret(), reveal);
    if (m_acting == 0 && owner.on_moved) owner.on_moved();
}

void Pane::change(std::vector<text::Edit> edits, std::vector<Cursor> after, TypingRun::Kind kind) {
    const double time = now();
    const bool join = run.goes_on(kind, document, time);
    document.apply(std::move(edits), std::move(after), join);
    run.note(kind, document, time);
}

void Pane::keep_place(const std::function<void()>& action) {
    const bool caret_seen = screen.sees(caret());
    const std::optional<Screen::Held> held = caret_seen ? screen.hold(caret()) : screen.hold_top();
    action();
    if (held) screen.put_back(*held);
    if (caret_seen) screen.keep_seen(caret());
}

void Pane::follow(const text::Text& now, const std::vector<text::Change>& changes) {
    // What is at the top of the window stays there when lines come or go above it.
    std::optional<Screen::Held> top = screen.hold_top();
    layout.changed(now, changes);
    closers.follow(changes);
    snippet.follow(changes);
    marks.follow(changes);
    cards.follow(changes);
    finding.follow(changes);
    screen.forget_widest();
    for (const text::Change& change : changes) {
        if (top) top->place = moved(top->place, change);
        find_bar.start = moved(find_bar.start, change);
        find_bar.shown = {moved(find_bar.shown.anchor, change), moved(find_bar.shown.head, change)};
    }
    if (top) screen.put_back(*top);
    if (m_acting > 0) return;
    platform::repaint();
    if (owner.on_moved) owner.on_moved();
}

} // namespace guoi::editor
