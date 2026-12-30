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
constexpr float kBeside = 14;  // to the right edge: the thin scroll bar stays free
constexpr float kAbove = 8;
constexpr float kInside = 7;
constexpr float kBetween = 6;  // the two lines
constexpr float kLine = 29;
constexpr float kButton = 28;
constexpr float kCount = 92;   // "1,234 of 5,678": the buttons stay where they are while it changes
constexpr int kOverCode = 30;  // below the cards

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

// Shortcuts inside the bar. The letters are free on every keyboard.
bool press_in_bar(Pane& pane, int key, int mods, bool replacing) {
    text::SearchFor wanted = pane.finding.wanted();
    if (mods == keys::kAlt) {
        if (key == 'C') wanted.match_case = !wanted.match_case;
        else if (key == 'W') wanted.whole_word = !wanted.whole_word;
        else if (key == 'R') wanted.pattern = !wanted.pattern;
        else return false;
        look_for(pane, std::move(wanted));
        return true;
    }
    // From field to field: the buttons between them come after a second Tab.
    if (key == keys::kTab && pane.find_bar.replaces && replacing == (mods == keys::kShift) && (mods & ~keys::kShift) == 0) return write_in_bar(pane, !replacing), true;
    if (key != keys::kEnter && key != keys::kNumberPadEnter) return false;
    if (replacing && mods == keys::kCtrl) return replace_all(pane), true;
    if (!replacing && mods == keys::kShift) return go_to_place(pane, true), true;
    return false;
}

Element words_field(Pane& pane, float width) {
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
    return look::field(*pane.ui, field).w(px(width)).shrink(0);
}

Element replace_field(Pane& pane, float width) {
    look::Field field;
    field.key = replace_key(pane);
    field.value = pane.find_bar.with;
    field.hint = "Replace with";
    field.change = pane.callback([](Pane& at, const std::string& words) { at.find_bar.with = words; });
    field.enter = pane.callback([](Pane& at) { replace_here(at); });
    field.escape = pane.callback([](Pane& at) { close_find(at); });
    field.look_at_key = pane.callback([](Pane& at, int key, int mods) { return press_in_bar(at, key, mods, true); });
    return look::field(*pane.ui, field).w(px(width)).shrink(0);
}

Element way_button(Pane& pane, std::string_view icon, std::string_view tip, bool text::SearchFor::*way) {
    const bool on = pane.finding.wanted().*way;
    return look::icon_button(*pane.ui, icon, tip, pane.callback([way](Pane& at) {
        text::SearchFor wanted = at.finding.wanted();
        wanted.*way = !(wanted.*way);
        look_for(at, std::move(wanted));
    }), on);
}

Element first_line(Pane& pane, float field_width) {
    bamboo::Ui& ui = *pane.ui;
    const bool more = pane.find_bar.replaces;
    Element out = div().flex_row().items_center().h(px(kLine)).shrink(0);
    out.child(look::icon_button(ui, more ? "ChevronDown" : "ChevronRight", more ? "Only find" : "Replace too (Ctrl H)", pane.callback([more](Pane& at) { show_replacing(at, !more); })));
    out.child(div().w(px(4)).shrink(0));
    out.child(words_field(pane, field_width));
    out.child(div().w(px(4)).shrink(0));
    out.child(way_button(pane, "TextCaseTitle", "Match big and small letters (Alt C)", &text::SearchFor::match_case));
    out.child(way_button(pane, "Text", "Whole words only (Alt W)", &text::SearchFor::whole_word));
    out.child(way_button(pane, "RegularExpression", "Use a pattern, such as \\d+ (Alt R)", &text::SearchFor::pattern));
    Element count = div().flex_row().items_center().justify_center().w(px(kCount)).shrink(0);
    count.child(look::label(count_words(pane), look::tokens().soft, look::kSmallText));
    out.child(std::move(count));
    const bool any = !pane.finding.places().list.empty();
    out.child(look::icon_button(ui, "ArrowUp", "Previous (Shift Enter)", any ? pane.callback([](Pane& at) { go_to_place(at, true); }) : std::function<void()>()));
    out.child(look::icon_button(ui, "ArrowDown", "Next (Enter)", any ? pane.callback([](Pane& at) { go_to_place(at, false); }) : std::function<void()>()));
    out.child(look::icon_button(ui, "Cancel", "Close (Esc)", pane.callback([](Pane& at) { close_find(at); })));
    return out;
}

Element second_line(Pane& pane, float field_width) {
    const bool any = !pane.finding.places().list.empty();
    Element out = div().flex_row().items_center().h(px(kLine)).shrink(0);
    out.child(div().w(px(kButton + 4)).shrink(0));
    out.child(replace_field(pane, field_width));
    out.child(div().w(px(kBetween)).shrink(0));
    look::Button one{.words = "Replace", .enabled = any, .tip = "Replace and go on (Enter)", .small = true};
    one.click = pane.callback([](Pane& at) { replace_here(at); });
    look::Button all{.words = "Replace all", .enabled = any, .tip = "Ctrl Enter", .small = true};
    all.click = pane.callback([](Pane& at) { replace_all(at); });
    out.child(look::button(*pane.ui, one));
    out.child(div().w(px(kBetween)).shrink(0));
    out.child(look::button(*pane.ui, all));
    return out;
}

} // namespace

float find_bar_height(const Pane& pane) {
    if (!pane.find_bar.open) return 0;
    const float lines = pane.find_bar.replaces ? 2 * kLine + kBetween : kLine;
    return kAbove + lines + 2 * kInside + 2;
}

void draw_find_bar(Pane& pane, Element& frame) {
    if (!pane.find_bar.open) return;
    const float room = pane.screen.area().w > 0 ? pane.screen.area().w : pane.ui->width();
    const float width = std::min(kWidest, room - 2 * kBeside);
    const float field_width = std::max(width - 2 * kInside - 2 - 7 * kButton - kCount - 8, 60.0f);
    Element bar = look::floating_box(width, 10).bg(look::tokens().frame).p(kInside).gap(kBetween);
    bar.absolute().top(kAbove).right(kBeside).index(kOverCode);
    bar.child(first_line(pane, field_width));
    if (pane.find_bar.replaces) bar.child(second_line(pane, field_width));
    if (const std::string& trouble = pane.finding.places().trouble; !trouble.empty()) {
        bar.child(look::label(trouble, look::tokens().error, look::kSmallText).pl(kButton + 6));
    }
    frame.child(std::move(bar));
}

} // namespace guoi::editor
