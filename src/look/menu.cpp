#include "look/menu.hpp"

#include "keys/keys.hpp"
#include "look/control.hpp"
#include "look/floating.hpp"
#include "look/keyboard.hpp"
#include "look/tips.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

namespace {

constexpr float kPadding = 5;
constexpr float kGroupLine = 9;
constexpr float kLeast = 180;
constexpr float kMost = 380;
constexpr float kAway = 8; // from the edge of the window
constexpr float kBeside = kPadding + 1; // the border is a pixel
constexpr std::string_view kList = "look/menu"; // the area it scrolls in

struct Menu {
    std::vector<MenuItem> items;
    float x = 0;
    float y = 0;
    bool ends_at_x = false; // else it starts there
    float window_width = 0; // when it opened; 0 = not drawn yet
    float window_height = 0;
    int chosen = -1;
    PointerWatch pointer;
};

std::optional<Menu>& open_one() {
    static std::optional<Menu> value;
    return value;
}

bool can_choose(const MenuItem& item) { return !item.words.empty() && item.enabled && item.run; }

// The menu closes first: what runs may open the next one, or a question.
void run_item(int at) {
    const Menu& menu = *open_one();
    if (at < 0 || at >= static_cast<int>(menu.items.size())) return;
    const MenuItem item = menu.items[static_cast<std::size_t>(at)];
    if (!can_choose(item)) return;
    close_menu();
    item.run();
}

float height_of(std::span<const MenuItem> items) {
    float height = 0;
    for (const MenuItem& item : items) height += item.words.empty() ? kGroupLine : kRow;
    return height;
}

// A menu that is higher than the window scrolls along with the keyboard.
void choose(Menu& menu, int at) {
    menu.chosen = at;
    if (Ui* const ui = window(); ui && menu.window_height > 0) {
        const float top = height_of(std::span(menu.items).first(static_cast<std::size_t>(at)));
        const float seen = menu.window_height - 2 * (kAway + kBeside);
        ui->set_scroll_offset(kList, std::clamp(ui->scroll_offset(kList), top + kRow - seen, top));
    }
    platform::repaint();
}

// Steps over lines and items that are off, and goes around at the ends.
void step(Menu& menu, int start, int by) {
    const int count = static_cast<int>(menu.items.size());
    for (int i = 0, at = start; i < count; ++i) {
        at = (at + by + count) % count;
        if (can_choose(menu.items[static_cast<std::size_t>(at)])) return choose(menu, at);
    }
}

char32_t small_letter(char32_t sign) { return sign >= U'A' && sign <= U'Z' ? sign + 32 : sign; }

// The next item that starts with this letter; again for the one after it.
void jump(Menu& menu, char32_t sign) {
    const int count = static_cast<int>(menu.items.size());
    for (int i = 1; i <= count; ++i) {
        const int at = (std::max(menu.chosen, -1) + i + count) % count;
        const MenuItem& item = menu.items[static_cast<std::size_t>(at)];
        if (!can_choose(item) || small_letter(static_cast<unsigned char>(item.words.front())) != small_letter(sign)) continue;
        return choose(menu, at);
    }
}

float wide(std::string_view words, float size) { return std::ceil(bamboo::txt::api::measure(text::all_seen(words), size).width); }

bool has_drawings(const Menu& menu) {
    return std::ranges::any_of(menu.items, [](const MenuItem& item) { return !item.icon.empty() || item.on; });
}

float width_of(const Menu& menu) {
    float widest = 0;
    for (const MenuItem& item : menu.items) {
        const float shortcut = item.shortcut.empty() ? 0 : wide(item.shortcut, kSmallText) + 28;
        widest = std::max(widest, wide(item.words, kTextSize) + shortcut);
    }
    const float around = 2 * kBeside + 18 + (has_drawings(menu) ? 24.0f : 0.0f);
    return std::clamp(widest + around + 2, kLeast, kMost);
}

Element line_in_menu() {
    return div().flex_col().justify_center().h(px(kGroupLine)).shrink(0).px(4).child(div().h(px(1)).full_width().bg(tokens().edge));
}

Element item_view(Ui& ui, const Menu& menu, int at) {
    const Tokens& t = tokens();
    const MenuItem& item = menu.items[static_cast<std::size_t>(at)];
    const bool chosen = at == menu.chosen;
    // Red words on a grey line are hard to read; the chosen one turns around.
    const Color words = item.risky ? (chosen ? t.on_solid : t.error) : t.text;
    Element out = div().flex_row().items_center().gap(8).h(px(kRow)).shrink(0).px(9).rounded(6);
    if (chosen) out.bg(item.risky ? t.danger : t.lift_pick);
    if (has_drawings(menu)) {
        const std::string drawing = item.on ? "Checkmark" : item.icon;
        Element place = div().w(px(16)).h(px(16)).shrink(0).flex_row().items_center().justify_center();
        if (!drawing.empty()) place.child(icon(drawing, 15, item.risky ? words : (chosen ? t.text : t.soft)));
        out.child(std::move(place));
    }
    out.child(label(item.words, words).grow());
    const Color weak = chosen ? (item.risky ? t.on_solid : t.text) : t.soft;
    if (!item.shortcut.empty()) out.child(label(item.shortcut, weak, kSmallText).shrink(0));
    if (!can_choose(item)) return out.opacity(0.42f);
    out.press_keeps_focus().on_click([at] { run_item(at); });
    out.on_hover_enter([&ui, at] {
        if (!open_one() || !open_one()->pointer.moved(ui) || open_one()->chosen == at) return;
        open_one()->chosen = at;
        platform::repaint();
    });
    return out;
}

// Opens down from its point, to the right or to the left of it; up, or moved, where it would leave the window.
struct Place {
    float left = 0;
    float top = 0;
};
Place place_of(const Menu& menu, float width, float height) {
    const float wanted = menu.ends_at_x ? menu.x - width : menu.x;
    const float left = std::clamp(wanted, kAway, std::max(kAway, menu.window_width - width - kAway));
    if (menu.y + height <= menu.window_height - kAway) return {left, menu.y};
    if (menu.y - height >= kAway) return {left, menu.y - height};
    return {left, std::max(kAway, menu.window_height - height - kAway)};
}

void show(Menu menu) {
    if (menu.items.empty()) return;
    hide_tip();
    if (Ui* const ui = window()) ui->set_scroll_offset(kList, 0); // not where the last one was left
    open_one() = std::move(menu);
    platform::repaint();
}

} // namespace

bool menu_open() { return open_one().has_value(); }

void close_menu() {
    if (!open_one()) return;
    open_one().reset();
    platform::repaint();
}

void open_menu(float x, float y, std::vector<MenuItem> items) {
    show({.items = std::move(items), .x = std::round(x), .y = std::round(y)});
}

void open_menu_ending_at(float right, float y, std::vector<MenuItem> items) {
    show({.items = std::move(items), .x = std::round(right), .y = std::round(y), .ends_at_x = true});
}

void key_in_menu(int key, char32_t sign) {
    Menu& menu = *open_one();
    const int count = static_cast<int>(menu.items.size());
    switch (key) {
    case keys::kEscape: case keys::kTab: return close_menu();
    case keys::kDown: return step(menu, menu.chosen, 1);
    case keys::kUp: return step(menu, menu.chosen < 0 ? 0 : menu.chosen, -1);
    case keys::kHome: return step(menu, -1, 1);
    case keys::kEnd: return step(menu, count, -1);
    case keys::kEnter: case keys::kNumberPadEnter: case ' ': return run_item(menu.chosen);
    default: if (sign != 0) jump(menu, sign);
    }
}

Element menu_view(Ui& ui) {
    Menu& menu = *open_one();
    if (menu.window_width == 0) {
        menu.window_width = ui.width();
        menu.window_height = ui.height();
        static_cast<void>(menu.pointer.moved(ui)); // where the pointer was when it opened
    }
    // What the menu was about has moved away under it.
    if (menu.window_width != ui.width() || menu.window_height != ui.height()) {
        open_one().reset();
        return {};
    }
    const float width = width_of(menu);
    const float height = std::min(height_of(menu.items) + 2 * kBeside, menu.window_height - 2 * kAway);
    const Place place = place_of(menu, width, height);
    Element box = floating_box(width, 10).absolute().left(place.left).top(place.top).h(px(height)).p(kPadding);
    Element list = scroll_area(kList);
    for (int i = 0; i < static_cast<int>(menu.items.size()); ++i) {
        list.child(menu.items[static_cast<std::size_t>(i)].words.empty() ? line_in_menu() : item_view(ui, menu, i));
    }
    box.child(bar_beside(std::move(list), kPadding));
    Element out = catcher(menu.window_width, menu.window_height);
    out.on_click(close_menu).on_right_click([](float, float) { close_menu(); });
    return out.child(std::move(box));
}

} // namespace guoi::look
