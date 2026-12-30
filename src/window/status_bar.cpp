#include "window/status_bar.hpp"

#include "window/small_parts.hpp"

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

Element part(Ui& ui, const StatusPart& what) {
    Element out = div().flex_row().items_center().gap(6).h(px(21)).px(kPad).rounded(6).shrink(0);
    if (!what.icon.empty()) out.child(look::icon(what.icon, 14, tokens().soft));
    out.child(look::label(what.words, tokens().soft, look::kSmallText));
    if (!what.click) return out;
    auto left = std::make_shared<float>(0.0f);
    out.on_layout([left](bamboo::Rect box) { *left = box.x; });
    out.on_click([left, click = what.click] { click(*left); }).cursor(bamboo::Cursor::Hand);
    hover_colour(out, tokens().raise);
    look::tip(ui, out, what.tip);
    return out;
}

} // namespace

Element status_bar(Ui& ui, const StatusBar& bar) {
    // The room for the pointer around each part is taken from the gaps, so the
    // words stand where they would without it.
    Element out = div().flex_row().items_center().h(px(look::kStatusBar)).shrink(0).pl(13 - kPad).pr(14 - kPad).gap(18 - 2 * kPad);
    out.clip();
    for (const StatusPart& one : bar.left) out.child(part(ui, one));
    out.child(bamboo::spacer());
    if (bar.notice) {
        if (std::optional<Element> line = bar.notice(ui)) out.child(std::move(*line));
    }
    for (const StatusPart& one : bar.right) out.child(part(ui, one));
    return out;
}

} // namespace guoi::window
