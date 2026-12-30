// The hand on the mouse: moving, clicking, dragging, the wheel.
#include "support/stage_state.hpp"

#include <bamboo/core/window_extras.hpp>

#include <utility>

namespace guoi::test {

void Stage::State::move_to(float x, float y) {
    std::vector<NodeId> left;
    for (NodeId id = element_at(frame(), ui.pointer.x, ui.pointer.y); ui.pointer.inside && id != bamboo::kInvalidNode; id = frame().node(id).parent) left.push_back(id);
    ui.pointer = {x, y, true};
    for (NodeId id = element_at(frame(), x, y); id != bamboo::kInvalidNode; id = frame().node(id).parent) std::erase(left, id);
    for (const NodeId id : left) {
        if (const auto tell = frame().node(id).on_hover_leave) tell();
    }
    for (NodeId id = element_at(frame(), x, y); id != bamboo::kInvalidNode; id = frame().node(id).parent) {
        const bamboo::Rect box = frame().node(id).rect;
        if (const auto tell = frame().node(id).on_hover_move) tell(x - box.x, y - box.y);
    }
    draw();
}

bool Stage::State::press_left() {
    bamboo::count_pointer_press();
    const NodeId hit = element_at(frame(), ui.pointer.x, ui.pointer.y);
    if (Node* field = upwards(hit, [](const Node& node) { return node.editable; })) {
        ui.focus_edit(field->key);
    } else {
        const Node* stop = upwards(hit, [](const Node& node) { return node.press_keeps_focus || (node.focusable && !node.key.empty()); });
        if (!stop) ui.field.clear(), ui.surface.clear();
        else if (!stop->press_keeps_focus) ui.request_focus(stop->key);
    }
    draw();
    // The view may have been built again: look once more, as a release does.
    Node* target = upwards(element_at(frame(), ui.pointer.x, ui.pointer.y), [](const Node& node) { return bool(node.on_click); });
    if (!target) return false;
    const auto click = target->on_click;
    click();
    return true;
}

void Stage::hover(float x, float y) {
    m_state->move_to(x - 1, y); // a hand never gets there in one jump
    m_state->move_to(x, y);
}

void Stage::click(float x, float y) {
    m_state->move_to(x, y);
    m_state->press_left();
    m_state->draw();
}

void Stage::right_click(float x, float y) {
    m_state->move_to(x, y);
    bamboo::count_pointer_press();
    // As in a real window: outside of a field it ends the typing there, and
    // gives the keyboard to nobody.
    const NodeId hit = element_at(frame(), x, y);
    const Node* field = upwards(hit, [](const Node& node) { return node.editable; });
    const Node* stop = upwards(hit, [](const Node& node) { return node.press_keeps_focus || node.focusable; });
    if (!field && !(stop && stop->press_keeps_focus)) m_state->ui.field.clear();
    if (const Node* target = upwards(hit, [](const Node& node) { return bool(node.on_right_click); })) {
        const auto open = target->on_right_click;
        open(x - target->rect.x, y - target->rect.y);
    }
    m_state->draw();
}

bool Stage::middle_click(float x, float y) {
    constexpr int kMiddle = 2;
    constexpr int kPressed = 1;
    constexpr int kLetGo = 0;
    m_state->move_to(x, y);
    bool taken = false;
    for (const int action : {kPressed, kLetGo}) {
        const Node* target = upwards(element_at(frame(), x, y), [](const Node& node) { return bool(node.on_pointer_button); });
        if (!target) continue; // the press may have opened something above it
        const auto press = target->on_pointer_button;
        taken = press(kMiddle, action, m_state->ui.held, x - target->rect.x, y - target->rect.y) || taken;
        m_state->draw();
    }
    return taken;
}

void Stage::hold_pointer(float x, float y) {
    m_state->move_to(x, y);
    const Node* target = upwards(element_at(frame(), x, y), [](const Node& node) { return bool(node.on_pointer_down); });
    if (!target) return;
    bamboo::count_pointer_press();
    m_state->held = target->key;
    if (target->focusable) m_state->ui.request_focus(target->key);
    const auto down = target->on_pointer_down;
    down(x - target->rect.x, y - target->rect.y);
    m_state->draw();
}

void Stage::drag_pointer(float x, float y) {
    m_state->ui.pointer = {x, y, true};
    const NodeId id = element_named(frame(), m_state->held);
    if (id == bamboo::kInvalidNode) return;
    const auto move = frame().node(id).on_pointer_move;
    if (move) move(x - frame().node(id).rect.x, y - frame().node(id).rect.y);
    m_state->draw();
}

void Stage::release_pointer() {
    const NodeId id = element_named(frame(), std::exchange(m_state->held, {}));
    if (id == bamboo::kInvalidNode) return;
    const bamboo::Rect box = frame().node(id).rect;
    const auto up = frame().node(id).on_pointer_up;
    if (up) up(m_state->ui.pointer.x - box.x, m_state->ui.pointer.y - box.y);
    m_state->draw();
}

bool Stage::wheel(float x, float y, float turned) {
    m_state->move_to(x, y);
    const Node* target = upwards(element_at(frame(), x, y), [](const Node& node) { return bool(node.on_wheel); });
    if (!target) return false;
    const auto turn = target->on_wheel;
    const bool taken = turn(0, turned);
    m_state->draw();
    return taken;
}

bool Stage::click(std::string_view words) {
    const bamboo::Rect place = place_of(words);
    if (place.w <= 0) return false;
    click(place.x + place.w / 2, place.y + place.h / 2);
    return true;
}

bool Stage::right_click(std::string_view words) {
    const bamboo::Rect place = place_of(words);
    if (place.w <= 0) return false;
    right_click(place.x + place.w / 2, place.y + place.h / 2);
    return true;
}

bool Stage::hover(std::string_view words) {
    const bamboo::Rect place = place_of(words);
    if (place.w <= 0) return false;
    hover(place.x + place.w / 2, place.y + place.h / 2);
    return true;
}

bool Stage::pick_up(std::string_view words) {
    if (!hover(words)) return false;
    const bamboo::PointerPosition at = m_state->ui.pointer;
    NodeId id = element_at(frame(), at.x, at.y);
    while (id != bamboo::kInvalidNode && !frame().node(id).drag_item) id = frame().node(id).parent;
    m_state->carried.begin(frame(), id, at.x, at.y);
    return m_state->carried.active;
}

void Stage::carry_to(float x, float y) {
    m_state->carried.update(frame(), x, y);
    m_state->move_to(x, y);
}

bool Stage::carry_to(std::string_view words) {
    const bamboo::Rect place = place_of(words);
    if (place.w <= 0) return false;
    carry_to(place.x + place.w / 2, place.y + place.h / 2);
    return true;
}

void Stage::let_go() {
    bamboo::DragSession& drag = m_state->carried;
    // What is there now: the view may have moved under a pointer that rested.
    drag.update(frame(), drag.x, drag.y);
    const bamboo::DropEvent drop{.item = drag.item, .group = drag.group, .items = drag.items, .target = drag.target,
                                 .x = drag.x, .y = drag.y, .side = drag.side};
    const auto take = drag.target_node == bamboo::kInvalidNode ? nullptr : frame().node(drag.target_node).on_drop;
    drag.reset();
    if (take) take(drop);
    m_state->draw();
}

} // namespace guoi::test
