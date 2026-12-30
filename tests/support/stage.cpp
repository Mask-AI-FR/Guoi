#include "support/stage.hpp"

#include "keys/keys.hpp"
#include "look/keyboard.hpp"
#include "platform/tasks.hpp"
#include "support/stage_state.hpp"

#include <bamboo/platform/desktop/IconImage.hpp>

#include <algorithm>
#include <fstream>

namespace guoi::test {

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

bool StageUi::scroll_into_view(std::string_view key, float margin) {
    const NodeId id = element_named(frame(), key);
    if (!inner || id == bamboo::kInvalidNode) return false;
    for (NodeId at = frame().node(id).parent; at != bamboo::kInvalidNode; at = frame().node(at).parent) {
        const Node& area = frame().node(at);
        if (!area.style.scroll.enabled || area.scroll_max <= 0 || area.scroll_key.empty()) continue;
        const float wanted = area.scroll_offset + frame().node(id).rect.y - area.rect.y - margin;
        inner->set_scroll_offset(area.scroll_key, std::clamp(wanted, 0.0f, area.scroll_max));
        dirty = true;
        return true;
    }
    return false;
}

// ── The keyboard ───────────────────────────────────────────────────────────

bool Stage::State::take_global(const bamboo::GlobalKeyEvent& event) {
    const auto handlers = ui.handlers; // one may take itself out
    for (const auto& [id, handler] : handlers) {
        if (handler(event).handled) return true;
    }
    return false;
}

void Stage::State::press(bamboo::GlobalKeyEvent event) {
    const bool letter = event.key >= 'A' && event.key <= 'Z';
    const bool sign = event.key > ' ' && event.key < 128;
    event.label = static_cast<char32_t>(letter ? event.key + 32 : sign ? event.key : 0);
    if (!take_global(event)) {
        if (!ui.surface.empty()) static_cast<void>(in_surface(event.key, event.mods));
        else if (!ui.field.empty()) in_field(event.key, event.mods);
    }
    draw();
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
void Stage::hold_keys(int mods) { m_state->ui.held = mods; }

bamboo::Rect Stage::place_of(std::string_view words) const {
    const std::vector<SeenText> texts = seen_texts(frame());
    // The last one: what lies over the rest is drawn last.
    const auto same = std::find_if(texts.rbegin(), texts.rend(), [&](const SeenText& text) { return text.words == words; });
    if (same != texts.rend()) return frame().node(same->id).rect;
    const auto part = std::find_if(texts.rbegin(), texts.rend(), [&](const SeenText& text) { return text.words.find(words) != std::string::npos; });
    return part == texts.rend() ? bamboo::Rect{} : frame().node(part->id).rect;
}

void Stage::press(int key, int mods) { m_state->press({.key = key, .mods = mods}); }
void Stage::press_again(int key, int mods) { m_state->press({.key = key, .action = static_cast<int>(bamboo::KeyAction::Repeat), .mods = mods}); }

void Stage::type(std::string_view text) {
    State& now = *m_state;
    for (const char sign : text) {
        const int key = sign >= 'a' && sign <= 'z' ? sign - 32 : sign;
        if (now.take_global({.key = key, .label = static_cast<char32_t>(static_cast<unsigned char>(sign))})) {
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
