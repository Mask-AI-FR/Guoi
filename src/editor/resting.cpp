#include "editor/resting.hpp"

#include "editor/pane.hpp"
#include "editor/words.hpp"
#include "platform/tasks.hpp"

#include <optional>

namespace guoi::editor {

namespace {

constexpr float kRest = 0.45f;  // seconds until help may open
constexpr float kLeave = 0.3f;  // enough to get to the card with the pointer

// The word or the signs right under the pointer; nothing over empty space.
std::optional<text::Range> word_under(const Pane& pane, float x, float y) {
    const Screen& screen = pane.screen;
    const int row = screen.row_at(y);
    if (x < screen.sizes().text || row < 0 || row >= pane.layout.rows()) return std::nullopt;
    const float cell = (x - screen.sizes().text + screen.scroll_x()) / screen.sizes().cell;
    const text::Position place = pane.layout.place(row, cell, false);
    const Line& line = pane.layout.line(place.line);
    if (place.column >= line.size() || cell > static_cast<float>(pane.layout.spot({place.line, line.size()}).cell)) return std::nullopt;
    if (line.bytes()[static_cast<std::size_t>(place.column)] == ' ' || line.bytes()[static_cast<std::size_t>(place.column)] == '\t') return std::nullopt;
    const WordRange word = word_at(line.bytes(), place.column);
    return text::Range{{place.line, word.from}, {place.line, word.to}};
}

} // namespace

void Resting::move(Pane& pane, float x, float y) {
    const bamboo::PointerPosition now = pane.ui->pointer_position();
    // Where it comes in is only the place to compare with: the window may have
    // come to the pointer.
    const bool moved = m_seen_at.inside && (now.x != m_seen_at.x || now.y != m_seen_at.y);
    m_seen_at = now;
    const std::optional<text::Range> word = pane.pointer.drag == PointerState::Drag::none ? word_under(pane, x, y) : std::nullopt;
    if (!word) {
        m_over = false;
        return end_soon(pane);
    }
    if ((m_over || m_told) && *word == m_word) {
        if (m_leaving) ++m_turn; // back on the same word: the help stays
        m_leaving = false;
        m_over = true;
        return;
    }
    if (m_told) tell_left(pane);
    const int turn = ++m_turn;
    m_over = moved;
    if (!moved) return;
    m_leaving = false;
    m_word = *word;
    platform::after(kRest, pane.callback([turn](Pane& later) { later.resting.tell_rests(later, turn); }));
}

void Resting::tell_rests(Pane& pane, int turn) {
    const bool on_screen = pane.ui->find(pane.key).valid(); // not another file by now
    if (m_turn != turn || !on_screen) return;
    m_told = true;
    if (pane.owner.on_rest) pane.owner.on_rest(m_word.start);
}

void Resting::leave(Pane& pane) {
    m_seen_at.inside = false;
    end_soon(pane);
}

void Resting::end_soon(Pane& pane) {
    if (!m_told) {
        ++m_turn;
        m_over = false;
        return;
    }
    if (m_leaving) return;
    m_leaving = true;
    const int turn = ++m_turn;
    platform::after(kLeave, pane.callback([turn](Pane& later) {
        if (later.resting.m_turn == turn) later.resting.tell_left(later);
    }));
}

void Resting::stop(Pane& pane) {
    ++m_turn;
    m_over = false;
    m_leaving = false;
    if (m_told) tell_left(pane);
}

void Resting::tell_left(Pane& pane) {
    m_told = false;
    m_leaving = false;
    m_over = false;
    if (pane.owner.on_leave) pane.owner.on_leave();
}

} // namespace guoi::editor
