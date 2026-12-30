#include "terminal/input.hpp"

#include "keys/keys.hpp"
#include "platform/tasks.hpp"
#include "terminal/actions.hpp"
#include "terminal/drawing.hpp"
#include "terminal/link_actions.hpp"

#include <algorithm>
#include <cmath>

namespace guoi::terminal {

namespace {

using Drag = PointerState::Drag;
using Step = Selection::Step;

constexpr double kDoubleClick = 0.4;
constexpr float kSameSpot = 5;
constexpr float kScrollAtEdge = 0.05f; // seconds between two steps
constexpr float kBarReach = 14;        // the thin bar is easier to catch from a little beside it
constexpr int kRowsPerNotch = 3;
constexpr int kWheelUp = 4; // buttons, for programs that listen to the mouse
constexpr int kWheelDown = 5;

void count_click(PointerState& pointer, float x, float y) {
    const double now = seconds_now();
    const bool again = now - pointer.click_time < kDoubleClick && std::abs(x - pointer.click_x) < kSameSpot && std::abs(y - pointer.click_y) < kSameSpot;
    pointer.clicks = again ? pointer.clicks % 3 + 1 : 1;
    pointer.click_time = now;
    pointer.click_x = x;
    pointer.click_y = y;
}

// The mouse belongs to the program when it asked for it; Shift takes it back.
bool is_for_program(const Pane& pane, const Screen& screen) { return pane.running() && screen.wants_mouse() && (pane.held_keys() & keys::kShift) == 0; }

int row_on_screen(const Pane& pane, float y) { return static_cast<int>(std::floor((y - kSpaceAbove) / pane.sizes.row)); }

// The cell under the pointer. After a single click, which selects sign by sign,
// the nearest edge of one.
Place place_of_pointer(const Pane& pane, const Screen& screen) {
    const bool between = pane.pointer.clicks == 1;
    const std::int64_t first = pane.first_shown(screen);
    const float cell = (pane.pointer.x - kSpaceLeft) / pane.sizes.cell;
    const std::int64_t row = first + row_on_screen(pane, pane.pointer.y);
    if (row < first) return {std::max(row, screen.first_row()), 0};
    const int last = screen.size().columns - (between ? 0 : 1);
    if (row >= screen.end_row()) return {screen.end_row() - 1, last};
    return {row, std::clamp(static_cast<int>(between ? std::round(cell) : std::floor(cell)), 0, last)};
}

void tell_program(const Pane& pane, Screen& screen, float x, float y) {
    const auto hidden = static_cast<int>(pane.first_shown(screen) - screen.screen_row());
    screen.mouse_moved(row_on_screen(pane, y) + hidden, static_cast<int>(std::floor((x - kSpaceLeft) / pane.sizes.cell)), pane.held_keys());
}

struct Bar {
    bamboo::Rect thumb;
    std::int64_t oldest = 0;
    std::int64_t end = 0;
};

Bar bar_of(const Pane& pane) {
    const Session::Turn screen(*pane.session);
    if (screen->full_screen()) return {};
    return {thumb_of(pane, screen->first_row(), screen->end_row(), pane.first_shown(*screen)), screen->first_row(), screen->end_row()};
}

void drag_bar(Pane& pane, float y) {
    const Bar bar = bar_of(pane);
    const float track = pane.area.h - 8 - bar.thumb.h;
    if (bar.thumb.w <= 0 || track <= 0) return;
    const float part = std::clamp((y - pane.pointer.grab - 4) / track, 0.0f, 1.0f);
    const auto rows = static_cast<float>(bar.end - bar.oldest - pane.size_that_fits().rows);
    pane.scroll_to(bar.oldest + static_cast<std::int64_t>(std::llround(part * rows)));
}

bool press_bar(Pane& pane, float x, float y) {
    if (x < pane.area.w - kBarReach) return false;
    const bamboo::Rect thumb = bar_of(pane).thumb;
    if (thumb.w <= 0) return false;
    const bool on_thumb = y >= thumb.y && y < thumb.y + thumb.h;
    pane.pointer.drag = Drag::bar;
    pane.pointer.grab = on_thumb ? y - thumb.y : thumb.h / 2;
    drag_bar(pane, y);
    return true;
}

void select_to(Pane& pane) {
    const Session::Turn screen(*pane.session);
    pane.selection.drag_to(*screen, place_of_pointer(pane, *screen));
}

// While the pointer is held above or below, the rows keep coming.
void keep_scrolling(Pane& pane) {
    platform::after(kScrollAtEdge, pane.callback([turn = pane.pointer.turn](Pane& own) {
        const float above = -own.pointer.y;
        const float below = own.pointer.y - own.area.h;
        if (own.pointer.turn != turn || own.pointer.drag != Drag::select || (above <= 0 && below <= 0)) return;
        const auto rows = static_cast<std::int64_t>(1 + std::max(above, below) / own.sizes.row); // faster further away
        own.scroll_by(above > 0 ? -rows : rows);
        select_to(own);
        keep_scrolling(own);
    }));
}

void begin_selection(Pane& pane, const Screen& screen) {
    const int clicks = pane.pointer.clicks;
    pane.pointer.drag = Drag::select;
    const Place place = place_of_pointer(pane, screen);
    if (clicks == 1 && (pane.held_keys() & keys::kShift) != 0) return pane.selection.extend_to(screen, place);
    pane.selection.begin(screen, place, clicks == 1 ? Step::signs : clicks == 2 ? Step::words : Step::lines);
}

} // namespace

void press_pointer(Pane& pane, float x, float y) {
    if (!pane.session) return;
    PointerState& pointer = pane.pointer;
    ++pointer.turn;
    pointer.x = x;
    pointer.y = y;
    pointer.drag = Drag::none;
    platform::repaint();
    count_click(pointer, x, y);
    if (press_bar(pane, x, y)) return;
    if ((pane.held_keys() & keys::kCtrl) != 0) {
        const auto open = pane.callback([](Pane& own, const LinkState& link) { open_link(own, link); });
        return with_link_at(pane, x, y, open);
    }
    const Session::Turn screen(*pane.session);
    if (!is_for_program(pane, *screen)) return begin_selection(pane, *screen);
    pointer.drag = Drag::program;
    pane.selection.clear();
    tell_program(pane, *screen, x, y);
    screen->mouse_pressed(1, true, pane.held_keys());
}

void move_pointer(Pane& pane, float x, float y) {
    PointerState& pointer = pane.pointer;
    pointer.x = x;
    pointer.y = y;
    if (!pane.session || pointer.drag == Drag::none) return;
    if (pointer.drag == Drag::bar) return drag_bar(pane, y);
    if (pointer.drag == Drag::program) return tell_program(pane, *Session::Turn(*pane.session), x, y);
    select_to(pane);
    platform::repaint();
    if (y >= 0 && y <= pane.area.h) return;
    ++pointer.turn; // the timer of the move before stops
    keep_scrolling(pane);
}

void release_pointer(Pane& pane) {
    PointerState& pointer = pane.pointer;
    ++pointer.turn;
    const Drag drag = std::exchange(pointer.drag, Drag::none);
    if (drag == Drag::select) offer_selection(pane);
    if (drag == Drag::program && pane.session) {
        const Session::Turn screen(*pane.session);
        tell_program(pane, *screen, pointer.x, pointer.y);
        screen->mouse_pressed(1, false, pane.held_keys());
    }
    platform::repaint();
}

void hover(Pane& pane, float x, float y) {
    pane.pointer.x = x;
    pane.pointer.y = y;
    if (!pane.session) return;
    follow_link(pane, x, y);
    const Session::Turn screen(*pane.session);
    if (is_for_program(pane, *screen)) tell_program(pane, *screen, x, y); // most ask only for moves with a button held
}

bool press_other_button(Pane& pane, const OtherButton& pressed) {
    constexpr int kRight = 1;
    constexpr int kMiddle = 2;
    if (!pane.session) return false;
    {
        const Session::Turn screen(*pane.session);
        if (is_for_program(pane, *screen)) {
            tell_program(pane, *screen, pressed.x, pressed.y);
            if (pressed.button == kRight || pressed.button == kMiddle) screen->mouse_pressed(pressed.button == kRight ? 3 : 2, pressed.down, pane.held_keys());
            return true;
        }
    }
    if (pressed.button != kMiddle) return false;
    if (pressed.down) paste_selection(pane);
    return true; // else the window would start to scroll
}

bool turn_wheel(Pane& pane, float turned) {
    if (!pane.session || turned == 0) return false;
    pane.pointer.wheel += turned * static_cast<float>(kRowsPerNotch);
    const auto rows = static_cast<int>(pane.pointer.wheel);
    pane.pointer.wheel -= static_cast<float>(rows);
    if (rows == 0) return true;
    {
        const Session::Turn screen(*pane.session);
        if (is_for_program(pane, *screen)) {
            // They count notches and not rows.
            tell_program(pane, *screen, pane.pointer.x, pane.pointer.y);
            for (int i = 0; i < std::max(std::abs(rows) / kRowsPerNotch, 1); ++i) screen->mouse_pressed(rows > 0 ? kWheelUp : kWheelDown, true, 0);
            return true;
        }
        if (screen->full_screen()) {
            // less and man know nothing about a mouse, but they know the arrows.
            for (int i = 0; i < std::abs(rows) && pane.running(); ++i) screen->key(rows > 0 ? keys::kUp : keys::kDown, 0);
            return true;
        }
    }
    pane.scroll_by(-rows);
    follow_link(pane, pane.pointer.x, pane.pointer.y);
    return true;
}

} // namespace guoi::terminal
