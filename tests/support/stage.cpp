#include "support/stage.hpp"

#include "keys/keys.hpp"
#include "look/keyboard.hpp"
#include "platform/tasks.hpp"
#include "support/screen.hpp"
#include "support/seen.hpp"
#include "support/stage_ui.hpp"

#include <bamboo/core/dragdrop.hpp>
#include <bamboo/core/window_extras.hpp>
#include <bamboo/platform/desktop/IconImage.hpp>

#include <algorithm>
#include <fstream>

namespace guoi::test {

namespace {

using bamboo::Node;
using bamboo::NodeId;

struct Timer {
    float at = 0;
    std::function<void()> task;
};

bamboo::Frame& frame() { return bamboo::detail::frame(); }

// The first ancestor, itself included, that `wanted` says yes to.
template <class Wanted> Node* upwards(NodeId from, Wanted wanted) {
    for (NodeId id = from; id != bamboo::kInvalidNode; id = frame().node(id).parent) {
        if (wanted(frame().node(id))) return &frame().node(id);
    }
    return nullptr;
}

} // namespace

struct Stage::State {
    std::function<bamboo::Element(bamboo::Ui&)> view;
    StageUi ui;
    bamboo::Embedded* screen = nullptr;
    std::vector<std::uint8_t> pixels;
    std::vector<Timer> timers;
    float now = 0;
    int builds = 0;
    std::string text; // of the field that has the keyboard, and what is selected in it
    std::size_t from = 0;
    std::size_t to = 0;
    std::vector<std::string> under_pointer; // keys, to know who was left
    bamboo::DragSession carried;

    void draw_once();
    void draw();
    void grant_wish();
    void show_what_it_holds();
    void enter();
    void move_to(float x, float y);
    bool press_left();
    bool in_surface(int key, int mods);
    void in_field(int key, int mods);
    void put(std::string_view words);
    [[nodiscard]] bool take_global(int key, int mods, char32_t label);
};

// ── Drawing ────────────────────────────────────────────────────────────────

void Stage::State::draw_once() {
    ui.dirty = false;
    screen->invalidate();
    pixels = screen->render(static_cast<int>(ui.wide), static_cast<int>(ui.high));
    grant_wish();
    show_what_it_holds();
    enter();
}

void Stage::State::draw() {
    if (!screen) return;
    platform::run_window_tasks();
    draw_once();
    // Something that asks for itself for ever must not hang the test.
    for (int i = 0; i < 8 && ui.dirty; ++i) draw_once();
}

void Stage::State::grant_wish() {
    if (ui.wish) {
        const FocusWish wish = *std::exchange(ui.wish, std::nullopt);
        const NodeId id = element_named(frame(), wish.key);
        if (id != bamboo::kInvalidNode) {
            if (wish.text) text = wish.text->text;
            else if (ui.field != wish.key) text = frame().node(id).text;
            ui.field = wish.is_field ? wish.key : std::string();
            ui.surface = wish.is_field ? std::string() : wish.key;
            from = wish.text ? wish.text->from : text.size();
            to = wish.text ? wish.text->to : text.size();
            ui.dirty = true;
        }
    }
    // What has the keyboard is gone from the view.
    const std::string& holder = ui.field.empty() ? ui.surface : ui.field;
    if (holder.empty() || element_named(frame(), holder) != bamboo::kInvalidNode) return;
    ui.field.clear();
    ui.surface.clear();
    ui.dirty = true;
}

// While a field has the keyboard, bamboui shows the words it holds itself and not
// those of the view. A view that changes them has to say so: look::fill_field().
void Stage::State::show_what_it_holds() {
    const NodeId id = element_named(frame(), ui.field);
    if (id != bamboo::kInvalidNode) frame().node(id).text = text;
}

// bamboui tells what the pointer is over again after every build.
void Stage::State::enter() {
    if (!ui.pointer.inside) return;
    for (NodeId id = element_at(frame(), ui.pointer.x, ui.pointer.y); id != bamboo::kInvalidNode; id = frame().node(id).parent) {
        if (const auto tell = frame().node(id).on_hover_enter) tell();
    }
}

// ── The pointer ────────────────────────────────────────────────────────────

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

// ── The keyboard ───────────────────────────────────────────────────────────

bool Stage::State::take_global(int key, int mods, char32_t label) {
    const auto handlers = ui.handlers; // one may take itself out
    for (const auto& [id, handler] : handlers) {
        if (handler({.key = key, .mods = mods, .label = label}).handled) return true;
    }
    return false;
}

bool Stage::State::in_surface(int key, int mods) {
    for (NodeId id = element_named(frame(), ui.surface); id != bamboo::kInvalidNode; id = frame().node(id).parent) {
        const auto on_key = frame().node(id).on_key;
        if (on_key && on_key(key, 1, mods)) return true;
    }
    return false;
}

void Stage::State::put(std::string_view words) {
    text.replace(std::min(from, to), std::max(from, to) - std::min(from, to), words);
    from = to = std::min(from, to) + words.size();
    const NodeId id = element_named(frame(), ui.field);
    if (id == bamboo::kInvalidNode) return;
    if (const auto changed = frame().node(id).on_text_change) changed(text);
}

void Stage::State::in_field(int key, int mods) {
    const NodeId id = element_named(frame(), ui.field);
    if (key == 'A' && mods == keys::kCtrl) from = 0, to = text.size();
    if (key == keys::kBackspace) {
        if (from == to && from > 0) --from;
        put({});
    }
    if (key == keys::kEnter) {
        const Node* listens = upwards(id, [](const Node& node) { return bool(node.on_enter); });
        if (const auto enter = listens ? listens->on_enter : nullptr) enter();
        else if (frame().node(id).multiline) put("\n");
    }
    if (key == keys::kEscape) {
        const Node* listens = upwards(id, [](const Node& node) { return bool(node.on_escape); });
        const auto escape = listens ? listens->on_escape : nullptr;
        ui.field.clear();
        if (escape) escape();
    }
}

// ── The outside ────────────────────────────────────────────────────────────

Stage::Stage(std::function<bamboo::Element(bamboo::Ui&)> view, int width, int height) : m_state(std::make_unique<State>()) {
    State& now = *m_state;
    now.view = std::move(view);
    now.ui.wide = static_cast<float>(width);
    now.ui.high = static_cast<float>(height);
    platform::set_window_hooks({.wake = [] {},
                                .repaint = [&now] { now.ui.dirty = true; },
                                .after = [&now](float seconds, std::function<void()> task) { now.timers.push_back({now.now + seconds, std::move(task)}); }});
    now.screen = hidden_screen([&now](bamboo::Ui& inner) {
        now.ui.inner = &inner;
        ++now.builds;
        return now.view(now.ui);
    });
    bamboo::detail::set_drag_session(&now.carried);
    now.draw();
}

Stage::~Stage() {
    platform::set_window_hooks({});
    look::forget_window();
    bamboo::detail::set_drag_session(nullptr);
    // The screen outlives this stage and must not draw its view any more.
    static_cast<void>(hidden_screen([](bamboo::Ui&) { return bamboo::div(); }));
}

bool Stage::works() const { return m_state->screen != nullptr; }
void Stage::draw() { m_state->draw(); }
void Stage::draw_when_asked() {
    platform::run_window_tasks();
    if (m_state->ui.dirty) m_state->draw();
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
    if (const Node* target = upwards(element_at(frame(), x, y), [](const Node& node) { return bool(node.on_right_click); })) {
        const auto open = target->on_right_click;
        open(x - target->rect.x, y - target->rect.y);
    }
    m_state->draw();
}

bamboo::Rect Stage::place_of(std::string_view words) const {
    const std::vector<SeenText> texts = seen_texts(frame());
    // The last one: what lies over the rest is drawn last.
    const auto same = std::find_if(texts.rbegin(), texts.rend(), [&](const SeenText& text) { return text.words == words; });
    if (same != texts.rend()) return frame().node(same->id).rect;
    const auto part = std::find_if(texts.rbegin(), texts.rend(), [&](const SeenText& text) { return text.words.find(words) != std::string::npos; });
    return part == texts.rend() ? bamboo::Rect{} : frame().node(part->id).rect;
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

void Stage::press(int key, int mods) {
    State& now = *m_state;
    const bool letter = key > ' ' && key < 128;
    const char32_t label = letter && key >= 'A' && key <= 'Z' ? static_cast<char32_t>(key + 32) : static_cast<char32_t>(letter ? key : 0);
    if (!now.take_global(key, mods, label)) {
        if (!now.ui.surface.empty()) static_cast<void>(now.in_surface(key, mods));
        else if (!now.ui.field.empty()) now.in_field(key, mods);
    }
    now.draw();
}

void Stage::type(std::string_view text) {
    State& now = *m_state;
    for (const char sign : text) {
        const int key = sign >= 'a' && sign <= 'z' ? sign - 32 : sign;
        if (now.take_global(key, 0, static_cast<char32_t>(static_cast<unsigned char>(sign)))) {
            now.draw();
            continue;
        }
        if (!now.ui.surface.empty() && !now.in_surface(key, 0)) {
            const Node* listens = upwards(element_named(frame(), now.ui.surface), [](const Node& node) { return bool(node.on_char); });
            if (const auto on_char = listens ? listens->on_char : nullptr) on_char(static_cast<unsigned char>(sign));
        } else if (!now.ui.field.empty()) {
            now.put(std::string_view(&sign, 1));
        }
        now.draw();
    }
}

void Stage::wait(float seconds) {
    State& now = *m_state;
    const float end = now.now + seconds;
    while (true) {
        const auto next = std::ranges::min_element(now.timers, {}, &Timer::at);
        if (next == now.timers.end() || next->at > end) break;
        const Timer timer = *next;
        now.timers.erase(next);
        now.now = std::max(now.now, timer.at);
        timer.task();
        now.draw();
    }
    now.now = end;
}

void Stage::resize(int width, int height) {
    m_state->ui.wide = static_cast<float>(width);
    m_state->ui.high = static_cast<float>(height);
    m_state->draw();
}

bool Stage::shows(std::string_view words) const { return place_of(words).w > 0; }
std::string Stage::keyboard() const { return m_state->ui.field.empty() ? m_state->ui.surface : m_state->ui.field; }
int Stage::builds() const { return m_state->builds; }
std::string Stage::clipboard() const { return m_state->ui.clipboard; }

std::string Stage::words() const {
    std::string out;
    for (const SeenText& text : seen_texts(frame())) out += text.words + "\n";
    return out;
}

bool Stage::save(const std::string& path) {
    bamboo::desktop::IconBitmap picture;
    picture.width = static_cast<int>(m_state->ui.wide);
    picture.height = static_cast<int>(m_state->ui.high);
    picture.rgba = m_state->pixels;
    std::vector<std::uint8_t> png;
    if (picture.rgba.empty() || !bamboo::desktop::encode_png_bitmap(picture, png, nullptr)) return false;
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return file.good();
}

} // namespace guoi::test
