#include "editor/pointer.hpp"

#include "editor/bars.hpp"
#include "editor/clipboard.hpp"
#include "editor/drawing.hpp"
#include "editor/fold_commands.hpp"
#include "editor/pane.hpp"
#include "editor/words.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::editor {

namespace {

using Drag = PointerState::Drag;
using text::Position;

constexpr double kDoubleClick = 0.4;
constexpr float kSameSpot = 5;
constexpr float kScrollAtEdge = 0.05f; // seconds between two steps

struct Range {
    std::size_t from = 0;
    std::size_t to = 0;
};

bool inside(const bamboo::Rect& box, float x, float y) { return box.w > 0 && x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h; }

int count_click(PointerState& pointer, float x, float y) {
    const double now = Pane::now();
    const bool again = now - pointer.click_time < kDoubleClick && std::abs(x - pointer.click_x) < kSameSpot && std::abs(y - pointer.click_y) < kSameSpot;
    pointer.clicks = again ? pointer.clicks % 3 + 1 : 1;
    pointer.click_time = now;
    pointer.click_x = x;
    pointer.click_y = y;
    return pointer.clicks;
}

// What one press at a place means: a point, a word or a line.
Range range_at(const Pane& pane, Position place, Drag drag) {
    const std::size_t start = pane.text().line_start(place.line);
    if (drag == Drag::lines) return {start, place.line + 1 < pane.text().line_count() ? pane.text().line_start(place.line + 1) : pane.text().size()};
    if (drag != Drag::words) return {pane.text().offset(place), pane.text().offset(place)};
    const WordRange word = word_at(pane.layout.line(place.line).bytes(), place.column);
    return {start + static_cast<std::size_t>(word.from), start + static_cast<std::size_t>(word.to)};
}

// From what the press selected to what the pointer is over now.
void select_to(Pane& pane, Position place) {
    const PointerState& pointer = pane.pointer;
    const Range now = range_at(pane, place, pointer.drag);
    const bool back = now.from < pointer.from;
    std::vector<Cursor> cursors = pointer.others;
    cursors.push_back(back ? Cursor{pointer.to, now.from} : Cursor{pointer.from, std::max(now.to, pointer.to)});
    pane.act([&] {
        pane.run.stop();
        pane.document.set_cursors(std::move(cursors));
    }, Screen::Reveal::exact);
}

// While the pointer is held outside the code, the text keeps coming.
void keep_scrolling(Pane& pane) {
    const int turn = pane.pointer.turn;
    platform::after(kScrollAtEdge, pane.callback([turn](Pane& later) {
        const bool outside = later.pointer.y < 0 || later.pointer.y > later.screen.height();
        if (later.pointer.turn != turn || later.pointer.drag == Drag::none || later.pointer.drag == Drag::sideways || !outside) return;
        select_to(later, later.screen.place_at(later.pointer.x, later.pointer.y));
        keep_scrolling(later);
    }));
}

void start(Pane& pane, Position place, Drag drag, bool extend) {
    PointerState& pointer = pane.pointer;
    pointer.drag = drag;
    pointer.others.clear();
    if (extend) {
        const std::size_t anchor = pane.main_cursor().anchor;
        pointer.from = pointer.to = anchor;
    } else {
        const Range range = range_at(pane, place, drag);
        pointer.from = range.from;
        pointer.to = range.to;
    }
    select_to(pane, place);
}

// Alt+click: one cursor more, or one less when there is one at this place.
void toggle_cursor(Pane& pane, Position place) {
    const std::size_t at = pane.text().offset(place);
    std::vector<Cursor> cursors = pane.document.cursors();
    const auto same = std::find_if(cursors.begin(), cursors.end(), [at](const Cursor& cursor) { return cursor.from() <= at && at <= cursor.to(); });
    if (same != cursors.end() && cursors.size() > 1) {
        cursors.erase(same);
        pane.act([&] { pane.document.set_cursors(std::move(cursors)); }, Screen::Reveal::exact);
        return;
    }
    pane.pointer.drag = Drag::letters;
    pane.pointer.others = std::move(cursors);
    pane.pointer.from = pane.pointer.to = at;
    select_to(pane, place);
}

bool press_margin(Pane& pane, float x, float y) {
    const Sizes& sizes = pane.screen.sizes();
    if (x >= sizes.text - 4) return false;
    const int row = pane.screen.row_at(y);
    if (row < 0 || row >= pane.layout.rows()) return true;
    const int line = pane.layout.row(row).line;
    if (x >= sizes.bar - 5) {
        const std::vector<Bar> all = bars(pane.syntax.symbols(), pane.syntax.folds(), pane.text(), {line, line});
        if (const Bar* bar = bar_at(all, line)) toggle_part(pane, bar->whole);
        return true;
    }
    start(pane, {line, 0}, Drag::lines, (pane.held_keys() & keys::kShift) != 0);
    return true;
}

bool press_sideways(Pane& pane, float x, float y) {
    const bamboo::Rect thumb = sideways_thumb(pane);
    if (thumb.w <= 0 || y < thumb.y - 4 || x < pane.screen.sizes().text) return false;
    pane.pointer.drag = Drag::sideways;
    const bool on_thumb = x >= thumb.x && x < thumb.x + thumb.w;
    pane.pointer.grab = on_thumb ? x - thumb.x : thumb.w / 2;
    move_pointer(pane, x, y);
    return true;
}

} // namespace

bamboo::Rect sideways_thumb(const Pane& pane) {
    const float most = pane.screen.widest_x();
    const float left = pane.screen.sizes().text;
    const float track = pane.screen.area().w - left - 14;
    if (most <= 0 || track <= 40) return {};
    const float width = std::max(track * track / (track + most), 32.0f);
    return {left + (track - width) * pane.screen.scroll_x() / most, pane.screen.height() - 7, width, 4};
}

void press_pointer(Pane& pane, float x, float y) {
    PointerState& pointer = pane.pointer;
    ++pointer.turn;
    pointer.x = x;
    pointer.y = y;
    pointer.drag = Drag::none;
    const int clicks = count_click(pointer, x, y);
    if (press_sideways(pane, x, y) || press_margin(pane, x, y)) return;
    const Position place = pane.screen.place_at(x, y);
    if (inside(fold_button(pane, place.line), x, y)) {
        pane.layout.unfold(place.line);
        platform::repaint();
        return;
    }
    const int mods = pane.held_keys();
    if ((mods & keys::kCtrl) != 0 && pane.owner.on_follow) return pane.owner.on_follow(place);
    if ((mods & keys::kAlt) != 0) return toggle_cursor(pane, place);
    const Drag drag = clicks == 3 ? Drag::lines : (clicks == 2 ? Drag::words : Drag::letters);
    start(pane, place, drag, (mods & keys::kShift) != 0);
}

void move_pointer(Pane& pane, float x, float y) {
    PointerState& pointer = pane.pointer;
    pointer.x = x;
    pointer.y = y;
    if (pointer.drag == Drag::none) return;
    if (pointer.drag == Drag::sideways) {
        const bamboo::Rect thumb = sideways_thumb(pane);
        const float left = pane.screen.sizes().text;
        const float track = pane.screen.area().w - left - 14 - thumb.w;
        if (track > 0) pane.screen.scroll_x_to((x - pointer.grab - left) / track * pane.screen.widest_x());
        platform::repaint();
        return;
    }
    select_to(pane, pane.screen.place_at(x, y));
    if (y < 0 || y > pane.screen.height()) {
        ++pointer.turn; // the timer of the move before stops
        keep_scrolling(pane);
    }
}

void release_pointer(Pane& pane) {
    const Drag drag = std::exchange(pane.pointer.drag, Drag::none);
    ++pane.pointer.turn;
    if (drag != Drag::none && drag != Drag::sideways) offer_selection(pane);
}

void press_right(Pane& pane, float x, float y) {
    pane.owner.focus();
    const Position place = pane.screen.place_at(x, y);
    const std::size_t at = pane.text().offset(place);
    const std::vector<Cursor>& cursors = pane.document.cursors();
    const bool selected = std::any_of(cursors.begin(), cursors.end(), [at](const Cursor& cursor) { return !cursor.empty() && cursor.from() <= at && at <= cursor.to(); });
    if (!selected) {
        pane.act([&] {
            pane.run.stop();
            pane.document.set_cursors({{at, at}});
        }, Screen::Reveal::exact);
    }
    if (pane.owner.on_menu) pane.owner.on_menu(pane.screen.area().x + x, pane.screen.area().y + y);
}

void press_middle(Pane& pane, float x, float y) {
    pane.owner.focus();
    const bool on_the_code = x >= pane.screen.sizes().text - 4;
    if (on_the_code) paste_selection(pane, pane.screen.place_at(x, y));
}

bool turn_wheel(Pane& pane, float dx, float dy) {
    const int mods = pane.held_keys();
    if ((mods & keys::kCtrl) != 0) {
        if (pane.owner.on_zoom && dy != 0) pane.owner.on_zoom(dy > 0 ? 1 : -1);
        return true;
    }
    const float sideways = (mods & keys::kShift) != 0 && dx == 0 ? dy : dx;
    if (std::abs(sideways) < 0.01f || (std::abs(dy) > std::abs(dx) && (mods & keys::kShift) == 0)) return false;
    pane.screen.scroll_x_to(pane.screen.scroll_x() - sideways * 6 * pane.screen.sizes().cell);
    platform::repaint();
    return true;
}

} // namespace guoi::editor
