#include "terminal/pane.hpp"

#include "look/tokens.hpp"
#include "platform/tasks.hpp"
#include "terminal/colours.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace guoi::terminal {

namespace {

// Ascent plus descent of the code font, in parts of the letter size.
constexpr float kLetterHeight = 1.25f;
// Programs draw everything again for a new size, so they get only the one that
// somebody stops at.
constexpr float kSizeRests = 0.08f;
constexpr Size kSmallest{10, 2};

} // namespace

double seconds_now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

Pane::Pane(int own_number, std::string place, std::string what, Hooks with)
    : number(own_number), key("terminal-" + std::to_string(own_number)), folder(std::move(place)), command(std::move(what)), hooks(std::move(with)) {}

void Pane::measure(bamboo::Ui& in, float font_size) {
    ui = &in;
    sizes.font = font_size;
    sizes.row = std::round(font_size * 1.6f); // like the code
    sizes.cell = bamboo::txt::api::measure("M", font_size, 0, look::kCodeFont, bamboo::FontWeight::Regular).width;
    if (sizes.cell <= 0) sizes.cell = font_size * 0.6f;
    sizes.lift = std::round((sizes.row - font_size * kLetterHeight) / 2);
    sizes.pixel = 1 / std::max(in.scale(), 0.5f);
}

Size Pane::size_that_fits() const {
    const float across = (area.w - kSpaceLeft - kSpaceRight) / sizes.cell;
    const float down = (area.h - kSpaceAbove - kSpaceBelow) / sizes.row;
    return {std::max(static_cast<int>(across), kSmallest.columns), std::max(static_cast<int>(down), kSmallest.rows)};
}

void Pane::start(Size size) {
    if (session) return;
    asked_size = size;
    const auto tell = [this](std::function<void()> Hooks::* hook) {
        return callback([hook](Pane& own) {
            if (own.hooks.*hook) (own.hooks.*hook)();
        });
    };
    session = std::make_unique<Session>(Session::Start{folder, command, size, colours_to_tell()},
                                        Session::Hooks{tell(&Hooks::changed), tell(&Hooks::bell), tell(&Hooks::ended), tell(&Hooks::gone)});
}

void Pane::set_area(bamboo::Rect now) {
    if (now.x != area.x || now.y != area.y || now.w != area.w || now.h != area.h) platform::repaint();
    area = now;
    if (now.w <= 0 || now.h <= 0) return;
    const Size size = size_that_fits(); // other letters change it too
    if (!session) return start(size);
    if (size == asked_size) return;
    asked_size = size;
    platform::after(kSizeRests, callback([size](Pane& own) {
        if (own.asked_size == size) own.take_size(size);
    }));
}

void Pane::take_size(Size size) {
    const Size before = Session::Turn(*session)->size();
    if (size == before) return;
    const std::int64_t top_row = session->resize(size, top.value_or(0));
    if (top) top = top_row;
    if (size.columns != before.columns) selection.clear(); // long rows have other numbers now
    platform::repaint();
}

void Pane::restyle() {
    if (session) Session::Turn(*session)->colour = colours_to_tell();
}

// The end is where the last rows are, or the one with the caret while the
// panel is smaller than the program knows.
std::int64_t Pane::first_shown(const Screen& screen) const {
    const std::int64_t fits = size_that_fits().rows;
    const std::int64_t rows = screen.size().rows;
    const std::int64_t hidden = std::max<std::int64_t>(rows - fits, 0);
    const std::int64_t end = screen.screen_row() + std::clamp<std::int64_t>(screen.caret().row - screen.screen_row() - fits + 1, 0, hidden);
    if (!top || screen.full_screen()) return end;
    return std::clamp(*top, screen.first_row(), end);
}

void Pane::scroll_to(std::int64_t row) {
    if (!session) return;
    {
        const Session::Turn screen(*session);
        top.reset();
        const std::int64_t end = first_shown(*screen);
        if (row < end && !screen->full_screen()) top = std::max(row, screen->first_row());
    }
    platform::repaint();
}

void Pane::scroll_by(std::int64_t rows) {
    if (!session || rows == 0) return;
    const std::int64_t now = first_shown(*Session::Turn(*session));
    scroll_to(now + rows);
}

void Pane::to_the_end() {
    if (!top) return;
    top.reset();
    platform::repaint();
}

float Pane::x_of(int cell) const {
    const float place = area.x + kSpaceLeft + static_cast<float>(cell) * sizes.cell;
    return std::round(place / sizes.pixel) * sizes.pixel - area.x;
}

float Pane::y_of(std::int64_t row, std::int64_t first) const {
    const float place = area.y + kSpaceAbove + static_cast<float>(row - first) * sizes.row;
    return std::round(place / sizes.pixel) * sizes.pixel - area.y;
}

} // namespace guoi::terminal
