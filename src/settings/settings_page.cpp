// The settings page: one calm column. Every change works at once.
#include "settings/settings.hpp"
#include "settings/settings_view.hpp"

#include "look/widgets.hpp"
#include "settings/shortcuts_view.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

namespace guoi::settings {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kColumn = 640;
constexpr float kSmallestSize = 9;
constexpr float kBiggestSize = 28;
constexpr float kStep = 60; // for one press of an arrow key
constexpr int kReleased = 0; // on_key() tells of it too

constexpr const char* kPage = "settings/page"; // what has the keyboard when the page opens
constexpr const char* kScroll = "settings";    // the window keeps how far down somebody was

std::string key_of_part(std::string_view words) { return "settings/part/" + std::string(words); }

// One of the parts of the page: its heading, then what the caller puts below.
Element part(std::string_view words) {
    Element heading = div().flex_col().pt(34).pb(8);
    heading.child(look::label(words, tokens().text, 15).font_weight(bamboo::FontWeight::SemiBold));
    return div().flex_col().key(key_of_part(words)).child(std::move(heading));
}

Element about(std::string_view words) {
    return look::label(words, tokens().soft, look::kSmallText).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f);
}

// Words on the left, what can be chosen on the right.
Element line(std::string_view words, Element control) {
    Element out = div().flex_row().items_center().gap(16).min_h(px(40));
    return out.child(look::label(words, tokens().text)).child(bamboo::spacer()).child(std::move(control));
}

Element switch_line(Ui& ui, bool Settings::* place, std::string_view words, std::string_view more) {
    Element out = div().flex_col().py(5);
    out.child(look::check_box(ui, current().*place, words, [place](bool on) { change([place, on](Settings& now) { now.*place = on; }); }));
    return out.child(div().flex_col().pl(26).child(about(more)));
}

Element size_control(Ui& ui, float Settings::* place, const std::string& what) {
    const float size = current().*place;
    const auto step = [place](float by) {
        change([place, by](Settings& now) { now.*place = std::clamp(std::round(now.*place) + by, kSmallestSize, kBiggestSize); });
    };
    // The same box as the choices above it, so the right edges are one line.
    Element out = div().flex_row().items_center().h(px(30)).px(3).rounded(9).bg(tokens().raise).shrink(0);
    out.child(look::icon_button(ui, "Subtract", "Smaller " + what, [step] { step(-1); }));
    Element number = div().flex_row().items_center().justify_center().w(px(28));
    out.child(number.child(look::label(std::to_string(static_cast<int>(std::round(size))), tokens().text)));
    return out.child(look::icon_button(ui, "Add", "Bigger " + what, [step] { step(1); }));
}

struct Piece {
    std::string text;
    syntax::Kind kind;
};

Element code_line(const std::vector<Piece>& pieces) {
    std::vector<bamboo::TextRun> runs;
    std::string all;
    for (const Piece& piece : pieces) {
        runs.push_back({.text = piece.text, .color = look::code_colour(piece.kind)});
        all += piece.text;
    }
    Element out = look::label(all, tokens().text, current().code_size).font_family(look::kCodeFont).leading(1.6f);
    return out.text_runs(std::move(runs));
}

// The size and the colours, seen on something real.
Element sample() {
    using syntax::Kind;
    Element out = div().flex_col().px(14).py(10).rounded(8).border(1, tokens().line).bg(tokens().slab).clip();
    out.child(code_line({{"def ", Kind::keyword}, {"price_of", Kind::function}, {"(", Kind::punctuation}, {"order", Kind::parameter}, {"):  ", Kind::punctuation}, {"# with tax", Kind::comment}}));
    out.child(code_line({{"    total", Kind::variable}, {" = ", Kind::punctuation}, {"sum", Kind::function}, {"(item.price ", Kind::variable}, {"for ", Kind::keyword}, {"item ", Kind::variable}, {"in ", Kind::keyword}, {"order)", Kind::variable}}));
    out.child(code_line({{"    return ", Kind::keyword}, {"round", Kind::function}, {"(total * ", Kind::variable}, {"1.2", Kind::number}, {", ", Kind::punctuation}, {"2", Kind::number}, {")", Kind::punctuation}}));
    return out;
}

Element look_group(Ui& ui) {
    const Settings& now = current();
    Element out = part("Look");
    // In the order of the words; Theme has another one.
    const std::vector<Theme> themes = {Theme::dark, Theme::light, Theme::system};
    const int theme = static_cast<int>(std::ranges::find(themes, now.theme) - themes.begin());
    out.child(line("Colours", look::choice(ui, {"Dark", "Light", "Like the desktop"}, theme, [themes](int at) {
        change([&](Settings& next) { next.theme = themes[static_cast<std::size_t>(at)]; });
    })));
    out.child(line("Accent colour", look::choice(ui, {"Green", "Blue"}, now.accent == look::Accent::green ? 0 : 1, [](int at) {
        change([&](Settings& next) { next.accent = at == 0 ? look::Accent::green : look::Accent::blue; });
    })));
    out.child(line("Size of the code", size_control(ui, &Settings::code_size, "code")));
    out.child(line("Size in the terminal", size_control(ui, &Settings::terminal_size, "text in the terminal")));
    return out.child(div().h(px(8))).child(sample());
}

Element writing_group(Ui& ui) {
    Element out = part("Writing");
    out.child(switch_line(ui, &Settings::suggestions, "Suggestions while typing", "A list of names that fit what you write. Tab takes one."));
    out.child(switch_line(ui, &Settings::smart_help, "Smart help", "Finds errors, suggests names after a dot and shows where a name comes from. Needs a small program for each language."));
    out.child(switch_line(ui, &Settings::close_brackets, "Close brackets and quotes", "Writing ( adds the ) behind it."));
    out.child(switch_line(ui, &Settings::format_on_save, "Tidy up the code when a file is saved", "Spaces and line breaks as the language wants them. Needs smart help."));
    out.child(switch_line(ui, &Settings::trim_on_save, "Remove spaces at the end of lines", "When a file is saved. Nobody sees them, but Git counts them as changes."));
    out.child(switch_line(ui, &Settings::save_on_leave, "Save when I go to another window", "Files that are not saved yet are saved by themselves."));
    return out;
}

Element title(Ui& ui, const std::function<void()>& open_file) {
    Element out = div().flex_row().items_center().gap(12);
    out.child(look::label("Settings", tokens().text, 22).font_weight(bamboo::FontWeight::SemiBold)).child(bamboo::spacer());
    if (!open_file) return out;
    return out.child(look::button(ui, {.words = "Open settings.json", .icon = "File", .tip = "All of this as text, for those who like to type", .click = open_file, .small = true}));
}

// The list of shortcuts alone is five windows long: one press leads to each part.
Element ways(Ui& ui, const std::vector<Extra>& extras) {
    std::vector<std::string> parts = {"Look", "Writing", "Shortcuts"};
    for (const Extra& extra : extras) parts.push_back(extra.title);
    Element out = div().flex_row().gap(2).pt(8).mx(-9); // the words, not the buttons, begin where the title does
    for (const std::string& name : parts) {
        const auto go = [&ui, key = key_of_part(name)] {
            look::first_control(ui, key);
            ui.scroll_into_view(key);
        };
        out.child(look::button(ui, {.words = name, .click = go, .small = true, .quiet = true}));
    }
    return out;
}

// For whoever reads the page without a mouse.
bool move_page(Ui& ui, float height, int key) {
    const float now = ui.scroll_offset(kScroll);
    const float most = ui.scroll_max(kScroll);
    const auto go = [&ui, most](float y) { return ui.set_scroll_offset(kScroll, std::clamp(y, 0.0f, most)), true; };
    switch (key) {
    case keys::kDown: return go(now + kStep);
    case keys::kUp: return go(now - kStep);
    case keys::kPageDown: return go(now + height - kStep);
    case keys::kPageUp: return go(now - height + kStep);
    case keys::kHome: return go(0);
    case keys::kEnd: return go(most);
    default: return false;
    }
}

// The page has the keyboard when it opens. Later a control in it has, and what
// that has no use for comes here as well.
void listen_to_keys(Ui& ui, Element& page) {
    const auto height = std::make_shared<float>(0.0f);
    // An arrow, or bamboui takes the page for text because it has the keyboard.
    page.key(kPage).focusable().cursor(bamboo::Cursor::Arrow).on_layout([height](bamboo::Rect box) { *height = box.h; });
    page.on_key([&ui, height](int key, int action, int mods) {
        if (action == kReleased) return false;
        if (key == keys::kTab && (mods & ~keys::kShift) == 0) return look::next_control(ui, mods != 0), true;
        return mods == 0 && move_page(ui, *height, key);
    });
}

} // namespace

void focus_settings_page(Ui& ui) { ui.request_focus(kPage); }

Element settings_page(Ui& ui, const std::vector<keys::Command>& commands, const std::vector<Extra>& extras, const std::function<void()>& open_file) {
    Element column = div().flex_col().full_width().max_w(px(kColumn));
    column.child(title(ui, open_file)).child(ways(ui, extras)).child(look_group(ui)).child(writing_group(ui));
    column.child(part("Shortcuts").child(shortcuts_view(ui, commands)));
    for (const Extra& extra : extras) column.child(part(extra.title).child(extra.build(ui)));
    // The room around the column belongs to the content: the scroll bar stays
    // at the edge of the page. It is a row because a row counts the lines of a
    // text at the width its child really gets, a column at its own: in a wide
    // window a text of two lines counted as one, and the headings above it lost
    // the height that was missing.
    Element room = div().flex_row().justify_center().full_width().shrink(0).px(24).pt(30).pb(60);
    Element page = look::scroll_area(kScroll).bg(tokens().slab).child(room.child(std::move(column)));
    listen_to_keys(ui, page);
    return page;
}

} // namespace guoi::settings
