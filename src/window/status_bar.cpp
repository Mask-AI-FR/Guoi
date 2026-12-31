#include "window/status_bar.hpp"

#include "window/small_parts.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kPad = 6;
constexpr float kIcon = 14;
constexpr float kBesideIcon = 6;
// The room for the pointer around each part is taken from the gaps, so the
// words stand where they would without it.
constexpr float kGap = 18 - 2 * kPad;
constexpr float kLeftEnd = 13 - kPad;
constexpr float kRightEnd = 14 - kPad;
constexpr float kFrame = 2; // the thin line around the window, on both sides

// What the branch keeps while others give way for it: nearly every name is
// shorter. And what it keeps in the end, when only it can still give way.
constexpr float kUsualBranch = 180;
constexpr float kShortestBranch = 80;

float width_of_words(const StatusPart& part) { return part.words.empty() ? 0 : std::ceil(look::room_for(part.words, look::kSmallText).width) + 1; }

float width_of(const StatusPart& part) {
    const float words = width_of_words(part);
    const float icon = part.icon.empty() ? 0 : kIcon + (words > 0 ? kBesideIcon : 0);
    return 2 * kPad + icon + words;
}

float width_of(const StatusBar& bar) {
    float out = kFrame + kLeftEnd + kRightEnd;
    for (const auto* part : {&bar.branch, &bar.changes, &bar.problems, &bar.smart_help, &bar.place, &bar.language}) {
        if (*part) out += width_of(**part) + kGap; // one gap each: the empty middle is one more part
    }
    return out;
}

// The least important first; the branch, the problems and the line stay longest.
void make_fit(StatusBar& bar, float width) {
    if (width_of(bar) <= width) return;
    const float whole_branch = bar.branch ? width_of(*bar.branch) : 0;
    const auto too_wide = [&](float branch) { return width_of(bar) - std::max(0.0f, whole_branch - branch) > width; };

    // Its icon stays, and says the words when the pointer rests on it.
    if (bar.smart_help && too_wide(kUsualBranch)) bar.smart_help->tip = std::exchange(bar.smart_help->words, {});
    for (std::optional<StatusPart>* part : {&bar.language, &bar.changes}) {
        if (too_wide(kUsualBranch)) part->reset();
    }
    // Only a desktop that gives every window a share of the screen makes one so narrow.
    for (std::optional<StatusPart>* part : {&bar.smart_help, &bar.place, &bar.problems}) {
        if (too_wide(kShortestBranch)) part->reset();
    }

    const float over = width_of(bar) - width;
    if (over <= 0 || !bar.branch) return;
    bar.branch->room = std::max(0.0f, width_of_words(*bar.branch) - over);
    bar.branch->tip = bar.branch->words;
}

Element part(Ui& ui, const StatusPart& what) {
    Element out = div().flex_row().items_center().gap(kBesideIcon).h(px(21)).px(kPad).rounded(6).shrink(0);
    if (!what.icon.empty()) out.child(look::icon(what.icon, kIcon, tokens().soft));
    if (!what.words.empty()) out.child(look::label_up_to(what.room, what.words, tokens().soft, look::kSmallText));
    look::tip(ui, out, what.tip);
    if (!what.click) return out;
    auto left = std::make_shared<float>(0.0f);
    out.on_layout([left](bamboo::Rect box) { *left = box.x; });
    out.on_click([left, click = what.click] { click(*left); }).cursor(bamboo::Cursor::Hand);
    hover_colour(out, tokens().raise);
    return out;
}

} // namespace

Element status_bar(Ui& ui, StatusBar bar) {
    make_fit(bar, ui.width());
    Element out = div().flex_row().items_center().h(px(look::kStatusBar)).shrink(0).pl(kLeftEnd).pr(kRightEnd).gap(kGap);
    out.clip();
    for (const auto* one : {&bar.branch, &bar.changes, &bar.problems}) {
        if (*one) out.child(part(ui, **one));
    }
    out.child(bamboo::spacer());
    for (const auto* one : {&bar.smart_help, &bar.place, &bar.language}) {
        if (*one) out.child(part(ui, **one));
    }
    return out;
}

} // namespace guoi::window
