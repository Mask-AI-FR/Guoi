#include "editor/find_bar.hpp"

#include "editor/find_commands.hpp"
#include "editor/pane.hpp"
#include "look/floating.hpp"
#include "look/widgets.hpp"

#include <algorithm>
#include <string>

namespace guoi::editor {

namespace {

using bamboo::div;
using bamboo::Element;
using bamboo::px;

constexpr float kWidest = 520;
constexpr float kNarrow = 440; // below it the field would be too short beside all the buttons
constexpr float kBeside = 14;  // to the right edge: the thin scroll bar stays free
constexpr float kAbove = 8;
constexpr float kInside = 7;
constexpr float kBetween = 6;  // the lines
constexpr float kLine = 29;
constexpr float kButton = 28;
constexpr float kGap = 4;
constexpr float kCount = 92;   // "1,234 of 5,678": the buttons stay where they are while it changes
constexpr int kOverCode = 30;  // below the cards

float width_of_bar(const Pane& pane) {
    const float room = pane.screen.area().w > 0 ? pane.screen.area().w : pane.ui->width();
    return std::min(kWidest, room - 2 * kBeside);
}
// Then the buttons that say how to look get a line of their own.
bool is_narrow(const Pane& pane) { return width_of_bar(pane) < kNarrow; }

float width_of_field(const Pane& pane) {
    const float beside = is_narrow(pane) ? 4 * kButton : 7 * kButton + kCount;
    return std::max(width_of_bar(pane) - 2 * kInside - 2 - 2 * kGap - beside, 60.0f);
}

std::string count_words(const Pane& pane) {
    if (!pane.find_bar.note.empty()) return pane.find_bar.note;
    if (pane.finding.wanted().words.empty()) return {};
    if (pane.finding.takes_long()) return "Searching";
    const Places& places = pane.finding.places();
    if (!places.trouble.empty()) return {};
    if (places.list.empty()) return "Not found";
    const std::string all = with_commas(places.list.size()) + (places.more ? "+" : "");
    const std::optional<std::size_t> here = pane.finding.at(pane.main_cursor());
    return here ? with_commas(*here + 1) + " of " + all : all + " found";
}

// With Alt a letter says how to look. These are free on every keyboard.
bool change_way(Pane& pane, int key) {
    text::SearchFor wanted = pane.finding.wanted();
    if (key == 'C') wanted.match_case = !wanted.match_case;
    else if (key == 'W') wanted.whole_word = !wanted.whole_word;
    else if (key == 'R') wanted.pattern = !wanted.pattern;
    else return false;
    look_for(pane, std::move(wanted));
    return true;
}

// Tab goes down to the lower field and Shift+Tab up again: the buttons between
// them come after a second one.
bool goes_to_other_field(const Pane& pane, int key, int mods, bool replacing) {
    return key == keys::kTab && pane.find_bar.replaces && mods == (replacing ? keys::kShift : 0);
}

// Shortcuts inside the bar.
bool press_in_bar(Pane& pane, int key, int mods, bool replacing) {
    if (mods == keys::kAlt) return change_way(pane, key);
    if (goes_to_other_field(pane, key, mods, replacing)) return write_in_bar(pane, !replacing), true;
    if (key != keys::kEnter && key != keys::kNumberPadEnter) return false;
    if (replacing && mods == keys::kCtrl) return replace_all(pane), true;
    if (!replacing && mods == keys::kShift) return go_to_place(pane, true), true;
    return false;
}

Element words_field(Pane& pane) {
    look::Field field;
    field.key = find_key(pane);
    field.value = pane.finding.wanted().words;
    field.hint = "Find";
    field.problem = pane.finding.places().trouble;
    field.change = pane.callback([](Pane& at, const std::string& words) {
        text::SearchFor wanted = at.finding.wanted();
        wanted.words = words;
        look_for(at, std::move(wanted));
    });
    field.enter = pane.callback([](Pane& at) { go_to_place(at, false); });
    field.escape = pane.callback([](Pane& at) { close_find(at); });
    field.look_at_key = pane.callback([](Pane& at, int key, int mods) { return press_in_bar(at, key, mods, false); });
    return look::field(*pane.ui, field).w(px(width_of_field(pane))).shrink(0);
}

Element replace_field(Pane& pane) {
    look::Field field;
    field.key = replace_key(pane);
    field.value = pane.find_bar.with;
    field.hint = "Replace with";
    field.change = pane.callback([](Pane& at, const std::string& words) { at.find_bar.with = words; });
    field.enter = pane.callback([](Pane& at) { replace_here(at); });
    field.escape = pane.callback([](Pane& at) { close_find(at); });
    field.look_at_key = pane.callback([](Pane& at, int key, int mods) { return press_in_bar(at, key, mods, true); });
    Element out = look::field(*pane.ui, field);
    // With its two buttons it has a line for itself, and takes what they leave.
    return is_narrow(pane) ? out.grow(1).min_w(px(60)) : out.w(px(width_of_field(pane))).shrink(0);
}

Element way_button(Pane& pane, std::string_view icon, std::string_view tip, bool text::SearchFor::*way) {
    const bool on = pane.finding.wanted().*way;
    return look::icon_button(*pane.ui, icon, tip, pane.callback([way](Pane& at) {
        text::SearchFor wanted = at.finding.wanted();
        wanted.*way = !(wanted.*way);
        look_for(at, std::move(wanted));
    }), on);
}

Element empty_line() { return div().flex_row().items_center().h(px(kLine)).shrink(0); }
Element space(float width) { return div().w(px(width)).shrink(0); }

void add_ways(Pane& pane, Element& line) {
    line.child(way_button(pane, "TextCaseTitle", "Match big and small letters (Alt C)", &text::SearchFor::match_case));
    line.child(way_button(pane, "Text", "Whole words only (Alt W)", &text::SearchFor::whole_word));
    line.child(way_button(pane, "RegularExpression", "Use a pattern, such as \\d+ (Alt R)", &text::SearchFor::pattern));
    if (is_narrow(pane)) line.child(bamboo::spacer());
    Element count = div().flex_row().items_center().justify_center().w(px(kCount)).shrink(0);
    line.child(count.child(look::label(count_words(pane), look::tokens().soft, look::kSmallText)));
}

Element first_line(Pane& pane) {
    bamboo::Ui& ui = *pane.ui;
    const bool more = pane.find_bar.replaces;
    Element out = empty_line();
    out.child(look::icon_button(ui, more ? "ChevronDown" : "ChevronRight", more ? "Only find" : "Replace too (Ctrl H)", pane.callback([more](Pane& at) { show_replacing(at, !more); })));
    out.child(space(kGap)).child(words_field(pane)).child(space(kGap));
    if (!is_narrow(pane)) add_ways(pane, out);
    const bool any = !pane.finding.places().list.empty();
    out.child(look::icon_button(ui, "ArrowUp", "Previous (Shift Enter)", any ? pane.callback([](Pane& at) { go_to_place(at, true); }) : std::function<void()>()));
    out.child(look::icon_button(ui, "ArrowDown", "Next (Enter)", any ? pane.callback([](Pane& at) { go_to_place(at, false); }) : std::function<void()>()));
    out.child(look::icon_button(ui, "Cancel", "Close (Esc)", pane.callback([](Pane& at) { close_find(at); })));
    return out;
}

Element ways_line(Pane& pane) {
    Element out = empty_line();
    out.child(space(kButton + kGap));
    add_ways(pane, out);
    return out;
}

Element replace_line(Pane& pane) {
    const bool any = !pane.finding.places().list.empty();
    Element out = empty_line();
    out.child(space(kButton + kGap)).child(replace_field(pane)).child(space(kBetween));
    look::Button one{.words = "Replace", .enabled = any, .tip = "Replace and go on (Enter)", .small = true};
    one.click = pane.callback([](Pane& at) { replace_here(at); });
    look::Button all{.words = "Replace all", .enabled = any, .tip = "Ctrl Enter", .small = true};
    all.click = pane.callback([](Pane& at) { replace_all(at); });
    out.child(look::button(*pane.ui, one)).child(space(kBetween)).child(look::button(*pane.ui, all));
    return out;
}

} // namespace

float find_bar_height(const Pane& pane) {
    if (!pane.find_bar.open) return 0;
    const int more_lines = (is_narrow(pane) ? 1 : 0) + (pane.find_bar.replaces ? 1 : 0);
    return kAbove + kLine + static_cast<float>(more_lines) * (kBetween + kLine) + 2 * kInside + 2;
}

void draw_find_bar(Pane& pane, Element& frame) {
    if (!pane.find_bar.open) return;
    Element bar = look::floating_box(width_of_bar(pane), 10).bg(look::tokens().frame).p(kInside).gap(kBetween);
    bar.absolute().top(kAbove).right(kBeside).index(kOverCode);
    // From its buttons too. The fields and the code have their own way to it.
    bar.on_key(pane.callback([](Pane& at, int key, int, int mods) {
        if (key != keys::kEscape || mods != 0) return false;
        close_find(at);
        return true;
    }));
    bar.child(first_line(pane));
    if (is_narrow(pane)) bar.child(ways_line(pane));
    if (pane.find_bar.replaces) bar.child(replace_line(pane));
    if (const std::string& trouble = pane.finding.places().trouble; !trouble.empty()) {
        bar.child(look::label(trouble, look::tokens().error, look::kSmallText).pl(kButton + 6));
    }
    frame.child(std::move(bar));
}

} // namespace guoi::editor
