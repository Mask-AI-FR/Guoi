#include "look/keyboard.hpp"

#include "look/widgets.hpp"

#include <bamboo/core/window_extras.hpp>

#include <vector>

namespace guoi::look {

namespace {

struct Place {
    std::string key;
    bool is_field = false;
};

struct Held {
    Place place;
    bool held = false;
    bool on_its_way = false; // given back, but the window was not built since
};

Held& held() {
    static Held value;
    return value;
}

Ui*& window_pointer() {
    static Ui* value = nullptr;
    return value;
}

bool& keys_lead() {
    static bool value = false;
    return value;
}

Place place_now(const Ui& ui) {
    if (!ui.focused_edit_key().empty()) return {std::string(ui.focused_edit_key()), true};
    return {std::string(ui.focused_surface_key()), false};
}

void put_keyboard(Ui& ui, const Place& place) {
    if (place.key.empty()) return;
    place.is_field ? ui.focus_edit(place.key) : ui.request_focus(place.key);
}

bamboo::NodeId find_node(const bamboo::Frame& frame, std::string_view key) {
    for (bamboo::NodeId id = 0; id < frame.node_count(); ++id) {
        if (frame.node(id).key == key) return id;
    }
    return bamboo::kInvalidNode;
}

void collect_places(const bamboo::Frame& frame, bamboo::NodeId id, std::vector<Place>& places) {
    const bamboo::Node& node = frame.node(id);
    const bool takes_keys = node.focusable || node.editable;
    if (takes_keys && !node.key.empty() && node.rect.w > 0 && node.rect.h > 0) places.push_back({node.key, node.editable});
    for (const bamboo::NodeId child : node.children) collect_places(frame, child, places);
}

std::vector<Place> places_in(std::string_view area) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    std::vector<Place> places;
    const bamboo::NodeId start = area.empty() ? frame.root() : find_node(frame, area);
    if (start == bamboo::kInvalidNode) return places;
    // Not the area itself, which only holds the keyboard until the first Tab.
    for (const bamboo::NodeId child : frame.node(start).children) collect_places(frame, child, places);
    return places;
}

// All of it can be seen in the areas that scroll around it.
bool in_sight(const bamboo::Frame& frame, bamboo::NodeId id) {
    const bamboo::Rect box = frame.node(id).rect;
    for (bamboo::NodeId at = frame.node(id).parent; at != bamboo::kInvalidNode; at = frame.node(at).parent) {
        const bamboo::Node& around = frame.node(at);
        if (!around.style.scroll.enabled) continue;
        if (box.y < around.rect.y || box.y + box.h > around.rect.y + around.rect.h) return false;
    }
    return true;
}

// The keyboard goes there, and there is where people look.
void go_to(Ui& ui, const Place& place) {
    put_keyboard(ui, place);
    const bamboo::Frame& frame = bamboo::detail::frame();
    if (!in_sight(frame, find_node(frame, place.key))) ui.scroll_into_view(place.key, 40);
    ui.request_repaint();
}

} // namespace

void set_window(Ui& ui) { window_pointer() = &ui; }
void forget_window() {
    window_pointer() = nullptr;
    held() = {}; // nothing of it can get the keyboard back
}
Ui* window() { return window_pointer(); }

void lead_by_keys(bool keys) { keys_lead() = keys; }
bool led_by_keys() { return keys_lead(); }

bool is_control(std::string_view key) { return key.starts_with("look/"); }

void hold_keyboard() {
    Held& now = held();
    if (now.held || !window()) return;
    // Given back a moment ago and not there yet: what has the keyboard now is
    // the menu that just closed.
    if (!now.on_its_way) now.place = place_now(*window());
    now.held = true;
    now.on_its_way = false;
}

void give_keyboard_back() {
    Held& now = held();
    if (!now.held || !window()) return;
    now.held = false;
    now.on_its_way = true;
    put_keyboard(*window(), now.place);
}

void keep_keyboard(Ui& ui, std::string_view own, const std::function<void()>& take) {
    const Place now = place_now(ui);
    // Tab leads to buttons, and a question over this one ends first.
    if (now.key == own || is_control(now.key)) return;
    Held& before = held();
    if (!now.key.empty()) before.place = now;
    before.held = true;
    before.on_its_way = false;
    take();
}

void keyboard_arrived() { held().on_its_way = false; }

void move_keyboard(Ui& ui, std::string_view area, bool back) {
    const std::vector<Place> places = places_in(area);
    if (places.empty()) return;
    const std::string now = place_now(ui).key;
    const int count = static_cast<int>(places.size());
    int at = back ? count : -1; // from nowhere: the first one, or the last
    for (int i = 0; i < count; ++i) {
        if (places[static_cast<std::size_t>(i)].key == now) at = i;
    }
    lead_by_keys(true);
    go_to(ui, places[static_cast<std::size_t>((at + (back ? -1 : 1) + count) % count)]);
}

void next_control(Ui& ui, bool back) { move_keyboard(ui, {}, back); }

void first_control(Ui& ui, std::string_view area) {
    const std::vector<Place> places = places_in(area);
    if (!places.empty()) go_to(ui, places.front());
}

void hold_typing() {
    if (Ui* now = window()) bamboo::hold_typing(*now);
}

bool PointerWatch::moved(const Ui& ui) {
    const bamboo::PointerPosition now = ui.pointer_position();
    if (now.x == m_x && now.y == m_y) return false;
    m_x = now.x;
    m_y = now.y;
    return true;
}

} // namespace guoi::look
