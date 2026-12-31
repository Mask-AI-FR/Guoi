#include "window/picture_page.hpp"

#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"

#include <bamboo/core/window_extras.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kStep = 1.25f;
constexpr float kFurthest = 0.02f;
constexpr float kClosest = 32;
constexpr float kAround = 24;

float room_for(float room, float size) { return std::max(room, size + 2 * kAround); }

// The part of the picture in the middle of the view: 0 at its beginning, 1 at its end.
float middle_of(float offset, float room, float size) { return (offset + room / 2 - (room_for(room, size) - size) / 2) / size; }
float offset_for(float middle, float room, float size) { return std::max(0.0f, (room_for(room, size) - size) / 2 + middle * size - room / 2); }

// bamboui keeps pictures by their path and does not look at the disk again. The
// same path in other words is a new picture for it: "/shop/./loaf.png". The
// number is written in "/" and "/.", so it stays short for a plot that some
// program draws anew all day.
std::string written_again(const std::string& path, int number) {
    const std::filesystem::path place = path;
    std::string out = place.parent_path().string();
    for (; number > 0; number /= 2) out += number % 2 == 1 ? "/." : "/";
    return out + "/" + place.filename().string();
}

} // namespace

PicturePage::PicturePage(std::string path, PictureContent picture) : m_path(std::move(path)), m_sheet{{}, picture}, m_next(Sheet{m_path, picture}) {}

// ── How big ────────────────────────────────────────────────────────────────

float PicturePage::fitting() const {
    const float across = (m_room.w - 2 * kAround) / static_cast<float>(m_sheet.picture.width);
    const float down = (m_room.h - 2 * kAround) / static_cast<float>(m_sheet.picture.height);
    // A small picture blown up would only show that it is small.
    return std::clamp(std::min(across, down), kFurthest, 1.0f);
}

bool PicturePage::zoom(int steps) {
    want_scale(steps == 0 ? 0 : m_wanted.value_or(scale()) * std::pow(kStep, static_cast<float>(steps)));
    return true;
}

void PicturePage::want_scale(float scale) {
    m_wanted = scale > 0 ? std::clamp(scale, kFurthest, kClosest) : 0;
    platform::repaint();
}

void PicturePage::take_scale(bamboo::Ui& ui) {
    if (!m_wanted || m_room.w <= 0) return;
    m_middle_x = middle_of(ui.scroll_offset_x(scroll_key()), m_room.w, wide());
    m_middle_y = middle_of(ui.scroll_offset(scroll_key()), m_room.h, high());
    m_scale = *std::exchange(m_wanted, std::nullopt);
    // The first try can come before bamboui knows how far one can scroll now.
    m_tries = 2;
}

void PicturePage::keep_middle(bamboo::Ui& ui) {
    if (m_tries == 0) return;
    --m_tries;
    ui.set_scroll_offset_x(scroll_key(), offset_for(m_middle_x, m_room.w, wide()));
    ui.set_scroll_offset(scroll_key(), offset_for(m_middle_y, m_room.h, high()));
    if (m_tries > 0) platform::repaint();
}

// ── The file ───────────────────────────────────────────────────────────────

void PicturePage::changed_on_disk(const std::vector<std::string>& paths) {
    if (!paths.empty() && std::ranges::find(paths, m_path) == paths.end()) return;
    const std::uint64_t known = m_next ? m_next->picture.stamp : m_sheet.picture.stamp;
    const auto look_again = [path = m_path, known]() -> Content {
        // The same as before: nothing to do. Gone or damaged for a moment, while
        // a program writes it: the picture stays as it was.
        if (platform::stamp(path) == known) return NoContent{};
        return read_content(path);
    };
    platform::in_background(look_again, m_lifetime.guard([this](const Content& content) { take_in(content); }));
}

void PicturePage::take_in(const Content& content) {
    const auto* picture = std::get_if<PictureContent>(&content);
    if (!picture) return;
    m_next = Sheet{written_again(m_path, m_loads), *picture};
    platform::repaint();
}

// The one before stays on the screen until this one can take its place.
void PicturePage::load(bamboo::Ui& ui, Sheet next) {
    const std::string path = next.path;
    bamboo::load_image(ui, path, m_lifetime.guard([this, load = ++m_loads, next = std::move(next)](bool works) {
        if (load != m_loads) return;
        m_state = works ? State::shown : State::damaged;
        m_sheet = next;
        platform::repaint();
    }));
}

// ── Drawing ────────────────────────────────────────────────────────────────

Element PicturePage::sheet(bamboo::Ui& ui) {
    Element out = div().flex_col().items_center().justify_center().shrink(0);
    out.w(px(room_for(m_room.w, wide()))).h(px(room_for(m_room.h, high())));
    out.child(div().w(px(wide())).h(px(high())).shrink(0).image_path(m_sheet.path).image_fit(bamboo::ImageFit::Contain));
    out.on_layout([this, &ui](bamboo::Rect) { keep_middle(ui); });
    return out;
}

Element PicturePage::area(bamboo::Ui& ui) {
    bamboo::ScrollOptions both;
    both.enabled = true;
    both.axis = bamboo::ScrollAxis::Both;
    // Else a picture that fits would need bars to see what is under the bars.
    both.reserve_space = false;
    Element out = div().flex_col().grow().min_h(px(0)).scroll_options(both).scroll_key(scroll_key());
    out.on_layout([this](bamboo::Rect room) {
        const bool same = room.w == m_room.w && room.h == m_room.h;
        m_room = room;
        if (!same) platform::repaint();
    });
    out.on_wheel([this, &ui](float, float y) {
        if ((ui.held_modifiers() & int(bamboo::KeyMod::Control)) == 0) return false;
        // A touchpad sends many small steps.
        want_scale(m_wanted.value_or(scale()) * std::pow(kStep, y));
        return true;
    });
    const bool ready = m_state == State::shown && m_room.w > 0; // the first build measures
    return ready ? out.child(sheet(ui)) : out;
}

Element PicturePage::foot(bamboo::Ui& ui) {
    Element out = div().flex_row().items_center().gap(4).h(px(38)).px(12).shrink(0);
    const PictureContent& picture = m_sheet.picture;
    out.child(look::label(std::to_string(picture.width) + " × " + std::to_string(picture.height), tokens().soft, look::kSmallText).pr(10));
    out.child(look::label(shown_size(picture.size), tokens().faint, look::kSmallText));
    if (m_state != State::shown || m_room.w <= 0) return out;
    out.child(bamboo::spacer());
    out.child(look::icon_button(ui, "ZoomOut", "Smaller", [this] { static_cast<void>(zoom(-1)); }));
    const std::string percent = std::to_string(static_cast<int>(std::lround(scale() * 100))) + "%";
    const bool own_size = scale() == 1;
    look::Button middle{.words = percent, .tip = own_size ? "Show all of it" : "Show it in its own size", .small = true};
    middle.click = [this, own_size] { want_scale(own_size ? 0 : 1); };
    out.child(look::button(ui, middle));
    return out.child(look::icon_button(ui, "ZoomIn", "Bigger", [this] { static_cast<void>(zoom(1)); }));
}

Element PicturePage::build(bamboo::Ui& ui) {
    if (m_next) load(ui, *std::exchange(m_next, std::nullopt));
    take_scale(ui);
    // Never a height in percent here: beside more files than fit in the window it is
    // as little as the foot needs, and then nothing of the picture is seen.
    Element out = div().flex_col().grow().min_h(px(0));
    if (m_state == State::damaged) {
        out.child(div().flex_col().items_center().justify_center().grow().child(look::label("This picture is damaged", tokens().soft)));
    } else {
        out.child(area(ui));
    }
    return out.child(foot(ui));
}

} // namespace guoi::window
