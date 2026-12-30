#include "editor/cards.hpp"

#include "editor/pane.hpp"
#include "editor/places.hpp"
#include "platform/tasks.hpp"

#include <bamboo/core/frame.hpp>

#include <algorithm>
#include <utility>

namespace guoi::editor {

namespace {

constexpr int kAboveAll = 40; // over the terminal and the side bar

void move_down(bamboo::Frame& frame, bamboo::NodeId id, float distance) {
    bamboo::Node& node = frame.node(id);
    node.rect.y += distance;
    for (const bamboo::NodeId child : node.children) move_down(frame, child, distance);
}

} // namespace

void Cards::show(std::string_view id, Card card) {
    const auto same = std::find_if(m_shown.begin(), m_shown.end(), [id](const Shown& one) { return one.id == id; });
    if (same != m_shown.end()) same->card = std::move(card);
    else m_shown.push_back({std::string(id), std::move(card)});
}

bool Cards::hide(std::string_view id) {
    return std::erase_if(m_shown, [id](const Shown& one) { return one.id == id; }) > 0;
}

bool Cards::shown(std::string_view id) const {
    return std::any_of(m_shown.begin(), m_shown.end(), [id](const Shown& one) { return one.id == id; });
}

void Cards::follow(const std::vector<text::Change>& changes) {
    for (Shown& one : m_shown) {
        for (const text::Change& change : changes) one.card.at = moved(one.card.at, change, Stick::before);
    }
}

// A card below its line is a list one works with, so it finds its place first,
// next to what one types. Those that only explain take the room that is left. Of
// each kind the newest goes first.
void Cards::find_places(const Pane& pane) {
    CardRoom room(pane.screen.area(), {0, 0, pane.ui->width(), pane.ui->height()});
    for (const bool explains : {false, true}) {
        for (auto one = m_shown.rbegin(); one != m_shown.rend(); ++one) {
            if (one->card.above != explains) continue;
            const std::optional<CardPlace> before = std::exchange(one->place, std::nullopt);
            one->node = bamboo::kInvalidNode;
            if (!one->card.build || pane.layout.folding().hides(one->card.at.line)) continue;
            one->place = room.give(pane.screen.rect_of(one->card.at), one->card, before);
        }
    }
}

void Cards::draw(Pane& pane, bamboo::Element& frame) {
    m_built_at = pane.screen.scroll_y();
    find_places(pane);
    // A card may close itself, or open another one, while it is built.
    const std::vector<Shown> now = m_shown;
    for (const Shown& one : now) {
        if (!one.place) continue;
        const bamboo::Rect& rect = one.place->box;
        bamboo::Element box = bamboo::div().absolute().left(rect.x).top(rect.y).w(bamboo::px(rect.w)).h(bamboo::px(rect.h)).index(kAboveAll);
        // Whoever clicks in a card goes on typing afterwards.
        box.press_keeps_focus();
        box.on_hover_enter(pane.callback([](Pane& at) { at.resting.enter_card(); }));
        box.on_hover_leave(pane.callback([](Pane& at) { at.resting.leave(at); }));
        box.child(one.card.build(*pane.ui));
        const auto kept = std::find_if(m_shown.begin(), m_shown.end(), [&](const Shown& same) { return same.id == one.id; });
        if (kept != m_shown.end()) kept->node = box.id();
        frame.child(std::move(box));
    }
}

void Cards::scrolled_to(float top) {
    const float distance = m_built_at - top;
    m_built_at = top;
    if (m_shown.empty() || distance == 0) return;
    bamboo::Frame& frame = bamboo::detail::frame();
    for (const Shown& one : m_shown) {
        if (one.node < frame.node_count()) move_down(frame, one.node, distance);
    }
    platform::repaint(); // once it rests: whether there is still room, and whether its place is seen
}

} // namespace guoi::editor
