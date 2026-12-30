#include "editor/hands.hpp"

#include "editor/screen.hpp"
#include "look/keyboard.hpp"
#include "look/tokens.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <stdexcept>

namespace guoi::test {

using editor::Cursor;

namespace {

constexpr std::string_view kCaret = "¦";
constexpr std::string_view kFrom = "«";
constexpr std::string_view kTo = "»";

struct Marked {
    std::string text;
    std::vector<Cursor> cursors;
};

Marked read(std::string_view marked) {
    Marked out;
    std::vector<std::size_t> anchors; // of selections whose caret is still to come
    bool caret_waits = false;         // the caret came first, its other end follows
    for (std::size_t at = 0; at < marked.size();) {
        const std::string_view rest = marked.substr(at);
        const std::size_t here = out.text.size();
        if (rest.starts_with(kCaret)) {
            out.cursors.push_back({anchors.empty() ? here : anchors.back(), here});
            caret_waits = anchors.empty();
            anchors.clear();
            at += kCaret.size();
        } else if (rest.starts_with(kFrom)) {
            anchors.push_back(here);
            at += kFrom.size();
        } else if (rest.starts_with(kTo)) {
            if (caret_waits) out.cursors.back().anchor = here;
            at += kTo.size();
        } else {
            out.text += rest.front();
            ++at;
        }
    }
    if (out.cursors.empty()) out.cursors.push_back({});
    return out;
}

// Small languages of the tests' own: what the editor does with a comment sign or
// an indent must not depend on the big list, nor on when colours arrive.
const syntax::Language& language_of(std::string_view file) {
    using syntax::Language;
    static const Language python{.id = "python", .name = "Python", .line_comment = "#"};
    static const Language go{.id = "go", .name = "Go", .line_comment = "//", .block_open = "/*", .block_close = "*/", .tabs = true};
    static const Language script{.id = "javascript", .name = "JavaScript", .line_comment = "//", .block_open = "/*", .block_close = "*/"};
    static const Language html{.id = "html", .name = "HTML", .block_open = "<!--", .block_close = "-->", .indent = 2};
    if (file.ends_with(".py")) return python;
    if (file.ends_with(".go")) return go;
    if (file.ends_with(".js")) return script;
    if (file.ends_with(".html")) return html;
    return syntax::plain_text();
}

// Words, places and colours, as one number.
std::size_t picture_of(const bamboo::Frame& frame) {
    std::size_t out = 0;
    const auto add = [&out](auto value) { out = (out * 1000003) ^ std::hash<decltype(value)>{}(value); };
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(frame.node_count()); ++id) {
        const bamboo::Node& node = frame.node(id);
        add(std::string_view(node.text));
        for (const float edge : {node.style.left, node.style.top, node.style.width.value, node.style.height.value}) add(edge);
        for (const float part : {node.style.bg.r, node.style.bg.g, node.style.bg.b, node.style.bg.a}) add(part);
        for (const bamboo::RectPaint& paint : node.paint_rects) {
            for (const float edge : {paint.rect.x, paint.rect.y, paint.rect.w, paint.rect.h}) add(edge);
        }
    }
    return out;
}

} // namespace

Hands::Hands(std::string_view marked, const std::string& file, const editor::Options& options) : Hands(marked, language_of(file), options) {}

Hands::Hands(std::string_view marked, const syntax::Language& language, const editor::Options& options) : Hands(text::Text(read(marked).text), language, options) {
    document.set_cursors(read(marked).cursors);
    build();
}

Hands::Hands(const text::Text& text, const syntax::Language& language, const editor::Options& options)
    : document(text), syntax(language, [this] { ui.asked = true; }), view("test", document, syntax) {
    syntax.reset(document.text());
    document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) { syntax.changed(now, changes); });
    view.set_options(options);
    look::set_window(ui); // messages ask it where the pointer is
    platform::set_window_hooks({[] {}, [this] { ui.asked = true; }, [this](float, std::function<void()> task) { m_waiting.push_back(std::move(task)); }});
    view.focus();
    build();
    build(); // the first one did not know how big the window is
}

Hands::~Hands() {
    platform::set_window_hooks({});
    look::forget_window();
    bamboo::detail::set_frame(nullptr);
}

void Hands::build() {
    const bool asked = std::exchange(ui.asked, false);
    bamboo::detail::set_frame(&m_frame);
    m_frame.begin(ui.width(), ui.height(), ++m_generation);
    const bamboo::Element built = view.build(ui);
    (void)built;
    if (!m_placed) lay_out({0, 0, ui.width(), ui.height()});
    m_placed = true;
    stop_at_the_end();
    const std::size_t before = std::exchange(m_picture, picture_of(m_frame));
    if (!asked && before != m_picture) m_silently = true;
    tell_pointer();
}

float Hands::scroll_end() const {
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        if (m_frame.node(id).scroll_key != "test/scroll") continue;
        return std::max(m_frame.node(m_frame.node(id).children.front()).style.height.value - m_area.h, 0.0f);
    }
    return 0;
}

// A window never scrolls beyond the end of what it shows.
void Hands::stop_at_the_end() {
    float& top = ui.scroll["test/scroll"];
    top = std::clamp(top, 0.0f, scroll_end());
}

void Hands::lay_out(bamboo::Rect area) {
    m_area = area;
    node("test/code").on_layout(area);
}

void Hands::tell_pointer() {
    if (!ui.pointer.inside) return;
    const auto hear = node("test/code").on_hover_move;
    hear(ui.pointer.x - m_area.x, ui.pointer.y - m_area.y);
}

bamboo::Element HeadlessUi::find(std::string_view key) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(frame.node_count()); ++id) {
        if (frame.node(id).key == key) return bamboo::Element(id);
    }
    return {};
}

bamboo::Node& Hands::node(std::string_view key) {
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        if (m_frame.node(id).key == key) return m_frame.node(id);
    }
    throw std::runtime_error("nothing on screen is called " + std::string(key));
}

std::string Hands::shows() const {
    std::string out = document.text().str();
    const std::vector<Cursor>& cursors = document.cursors();
    for (auto cursor = cursors.rbegin(); cursor != cursors.rend(); ++cursor) {
        const bool back = cursor->head < cursor->anchor;
        if (cursor->empty()) {
            out.insert(cursor->head, kCaret);
            continue;
        }
        out.insert(cursor->to(), back ? kTo : kCaret);
        out.insert(cursor->from(), back ? kCaret : kFrom);
    }
    return out;
}

void Hands::type(std::string_view signs) {
    for (std::size_t at = 0; at < signs.size();) {
        const text::Decoded sign = text::decode(signs, at);
        const auto on_char = node("test/code").on_char;
        CHECK(on_char(static_cast<unsigned>(sign.codepoint)));
        at += static_cast<std::size_t>(sign.bytes);
        build();
    }
}

void Hands::press(int key, int mods) {
    ui.held = mods;
    const auto on_key = node("test/code").on_key;
    (void)on_key(key, 1, mods);
    ui.held = 0;
    build();
}

void Hands::press(int key, int mods, int times) {
    for (; times > 0; --times) press(key, mods);
}

void Hands::run(std::string_view command) {
    for (const keys::Command& one : view.commands()) {
        if (one.id != "editor." + std::string(command)) continue;
        one.run();
        build();
        return;
    }
    FAIL("there is no command " << command);
}

std::pair<float, float> Hands::pixel(At at) {
    const editor::Sizes sizes = editor::sizes_for(13, document.text().line_count());
    return {sizes.text + static_cast<float>(at.cell) * sizes.cell + 1, 4 + (static_cast<float>(at.row) + 0.5f) * sizes.row - scrolled()};
}

void Hands::hold(At at, int mods) {
    const auto [x, y] = pixel(at);
    ui.held = mods;
    const auto press = node("test/code").on_pointer_down;
    press(x, y);
    ui.held = 0;
    build();
}

void Hands::drag(At at) {
    const auto [x, y] = pixel(at);
    const auto move = node("test/code").on_pointer_move;
    move(x, y);
    build();
}

void Hands::let_go() {
    const auto release = node("test/code").on_pointer_up;
    release(0, 0);
    build();
}

void Hands::click(At at, int mods, int times) {
    for (; times > 0; --times) {
        hold(at, mods);
        let_go();
    }
}

void Hands::click_pixel(float x, float y, int mods) {
    ui.held = mods;
    const auto press = node("test/code").on_pointer_down;
    press(x, y);
    ui.held = 0;
    build();
    let_go();
}

void Hands::right_click(At at) {
    const auto [x, y] = pixel(at);
    const auto press = node("test/code").on_right_click;
    press(x, y);
    build();
}

void Hands::middle_click(At at) {
    const auto [x, y] = pixel(at);
    for (const int action : {1, 0}) { // pressed, let go
        const auto press = node("test/code").on_pointer_button;
        CHECK(press(2, action, 0, x, y)); // else the window would start to scroll
        build();
    }
}

bool Hands::wheel(float dx, float dy, int mods) {
    ui.held = mods;
    const auto turn = node("test/code").on_wheel;
    const bool taken = turn(dx, dy);
    ui.held = 0;
    build();
    return taken;
}

void Hands::glide(float distance) {
    const float top = scrolled() + distance;
    ui.set_scroll_offset("test/scroll", top);
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        if (const auto tell = m_frame.node(id).on_scroll) return tell(top, 0, 0, 0);
    }
}

void Hands::scroll_to(float top) {
    ui.set_scroll_offset("test/scroll", top);
    ui.asked = true;
    build();
}

void Hands::rest(At at) {
    const auto [x, y] = pixel(at);
    for (const float step : {2.0f, 1.0f, 0.0f}) { // a hand never gets there in one jump
        ui.pointer = {m_area.x + x - step, m_area.y + y, true};
        tell_pointer();
    }
    build();
}

void Hands::find_pointer(At at) {
    const auto [x, y] = pixel(at);
    ui.pointer = {m_area.x + x, m_area.y + y, true};
    build();
}

void Hands::leave_code() {
    ui.pointer.inside = false;
    const auto leave = node("test/code").on_hover_leave;
    leave();
    build();
}

void Hands::wait() {
    const std::vector<std::function<void()>> now = std::exchange(m_waiting, {});
    for (const auto& task : now) task();
    build();
}

void Hands::resize(float width, float height) {
    lay_out({m_area.x, m_area.y, width, height});
    build();
}

void Hands::shift(float left) {
    lay_out({m_area.x + left, m_area.y, m_area.w - left, m_area.h});
    build();
}

void Hands::hide() {
    bamboo::detail::set_frame(&m_frame);
    m_frame.begin(ui.width(), ui.height(), ++m_generation);
    static_cast<void>(bamboo::div());
}

bool Hands::on_screen(std::string_view key) const {
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        if (m_frame.node(id).key == key) return true;
    }
    return false;
}

std::optional<bamboo::Rect> Hands::card_with(std::string_view key) const {
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        for (const bamboo::NodeId child : m_frame.node(id).children) {
            const bamboo::Style& style = m_frame.node(id).style;
            if (m_frame.node(child).key == key) return bamboo::Rect{style.left, style.top, style.width.value, style.height.value};
        }
    }
    return std::nullopt;
}

std::optional<bamboo::Rect> Hands::caret_box() {
    const bamboo::Color colour = look::tokens().here;
    const auto is_caret = [&](const bamboo::Style& style) {
        return style.width.value == 2 && style.bg.visible() && style.bg.r == colour.r && style.bg.g == colour.g && style.bg.b == colour.b;
    };
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        const bamboo::Style& style = m_frame.node(id).style;
        if (!is_caret(style)) continue;
        bamboo::Rect out{0, -scrolled(), style.width.value, style.height.value};
        for (bamboo::NodeId at = id; at != bamboo::kInvalidNode; at = m_frame.node(at).parent) {
            const bamboo::Style& box = m_frame.node(at).style;
            if (box.left != bamboo::kAuto) out.x += box.left;
            if (box.top != bamboo::kAuto) out.y += box.top;
        }
        return out;
    }
    return std::nullopt;
}

std::vector<std::string> Hands::written() const {
    std::vector<std::string> out;
    for (bamboo::NodeId id = 0; id < static_cast<bamboo::NodeId>(m_frame.node_count()); ++id) {
        if (!m_frame.node(id).text.empty()) out.emplace_back(m_frame.node(id).text);
    }
    return out;
}

} // namespace guoi::test
