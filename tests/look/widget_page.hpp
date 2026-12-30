// A page with every widget in every state, to look at: in a real window
// (guoi_look_trial) and in the pictures of the tests.
#pragma once

#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <string>
#include <vector>

namespace guoi::test {

class WidgetPage {
public:
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);

private:
    [[nodiscard]] bamboo::Element side(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element buttons(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element signs(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element choices(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element fields(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element openers(bamboo::Ui& ui);
    [[nodiscard]] std::vector<look::MenuItem> menu();
    [[nodiscard]] look::Question rename();
    void change_to(std::string words);

    int m_chosen = 3;
    bool m_first = true;
    bool m_second = false;
    int m_choice = 1;
    std::string m_last = "Nothing pressed yet";
    std::string m_search = "price";
    std::string m_empty;
    std::string m_long = "/home/ada/work/bakery/a folder with a very long name/and one more/prices.py";
    std::string m_message;
};

inline void WidgetPage::change_to(std::string words) {
    m_last = std::move(words);
    platform::repaint();
}

inline std::vector<look::MenuItem> WidgetPage::menu() {
    const auto pick = [this](std::string words) { return [this, words] { change_to(words); }; };
    return {{.words = "Open to the side", .icon = "SplitHorizontal", .run = pick("side")},
            {.words = "Copy path", .shortcut = "Ctrl Shift C", .icon = "Copy", .run = pick("copy")},
            {.words = "Show in the file manager", .icon = "FolderOpen", .run = pick("show")},
            {},
            {.words = "Rename", .shortcut = "F2", .icon = "Pencil", .run = [this] { look::ask(rename()); }},
            {.words = "Paste", .shortcut = "Ctrl V", .icon = "ClipboardPaste", .enabled = false, .run = pick("paste")},
            {.words = "Hidden files", .run = pick("hidden"), .on = true},
            {},
            {.words = "Delete", .shortcut = "Delete", .icon = "Delete", .risky = true, .run = pick("delete")}};
}

inline look::Question WidgetPage::rename() {
    look::Question out;
    out.title = "Rename prices.py";
    out.body = "Two other files use this name. They are changed too.";
    out.wants_text = true;
    out.text = "prices.py";
    out.hint = "New name";
    out.check = [](const std::string& text) {
        if (text.empty()) return std::string("A name is needed");
        return text == "basket.py" ? std::string("There is a file with this name already") : std::string();
    };
    out.answers = {{.words = "Cancel"}, {.words = "Rename", .main = true, .click = [this] { change_to("renamed to " + look::answer_text()); }}};
    return out;
}

inline bamboo::Element WidgetPage::side(bamboo::Ui& ui) {
    using namespace bamboo;
    Element out = div().flex_col().w(px(264)).shrink(0).px(8).pt(8).gap(0);
    const auto line = [&](int at, look::Row row) {
        row.chosen = m_chosen == at;
        row.click = [this, at] { m_chosen = at; platform::repaint(); };
        row.menu = [this](float x, float y) { look::open_menu(x, y, menu()); };
        out.child(look::row(ui, row));
    };
    line(0, {.words = "shop", .icon = "ChevronDown", .indent = 5, .strong = true});
    line(1, {.words = "basket.py", .file = "basket.py", .indent = 27});
    line(2, {.words = "customers.py", .file = "customers.py", .note = "M", .indent = 27});
    line(3, {.words = "prices.py", .file = "prices.py", .note = "3", .indent = 27});
    line(4, {.words = "a very long name that does not fit in here.ts", .file = "a.ts", .indent = 27});
    line(5, {.words = "main.py", .file = "main.py", .place = "shop/a long folder/with another one", .note = "12"});
    line(6, {.words = "price_list.json", .file = "price_list.json", .place = "data", .marks = {{0, 5}, {6, 8}}});
    line(7, {.words = "with the keyboard", .icon = "Search", .keyboard = true});
    out.child(div().h(px(10))).child(look::line_between()).child(div().h(px(10)));
    Element area = look::scroll_area("page-side");
    for (int i = 0; i < 40; ++i) {
        const std::string name = "file_" + std::to_string(i) + ".css";
        area.child(look::row(ui, {.words = name, .file = name, .click = [] {}}));
    }
    return out.child(std::move(area));
}

inline bamboo::Element WidgetPage::buttons(bamboo::Ui& ui) {
    using namespace bamboo;
    const auto pressed = [this](std::string words) { return [this, words] { change_to(words + " pressed"); }; };
    Element out = div().flex_row().items_center().gap(8);
    out.child(look::button(ui, {.words = "Commit", .main = true, .tip = "Save these changes in the history", .click = pressed("Commit")}));
    out.child(look::button(ui, {.words = "Run", .icon = "Play", .tip = "Run main.py", .click = pressed("Run")}));
    out.child(look::button(ui, {.words = "Cancel", .click = pressed("Cancel")}));
    out.child(look::button(ui, {.words = "Off", .icon = "Save", .enabled = false, .tip = "Nothing to save", .click = pressed("Off")}));
    out.child(look::button(ui, {.words = "Off", .main = true, .enabled = false, .click = pressed("Off")}));
    out.child(look::button(ui, {.words = "Delete", .icon = "Delete", .click = pressed("Delete"), .risky = true}));
    out.child(look::button(ui, {.words = "Delete 3 files", .main = true, .click = pressed("Delete 3"), .risky = true}));
    out.child(look::button(ui, {.words = "Stage", .icon = "Add", .click = pressed("Stage"), .small = true}));
    out.child(look::button(ui, {.words = "Undo", .click = pressed("Undo"), .small = true}));
    out.child(look::button(ui, {.words = "Shortcuts", .click = pressed("Shortcuts"), .small = true, .quiet = true}));
    return out;
}

inline bamboo::Element WidgetPage::signs(bamboo::Ui& ui) {
    using namespace bamboo;
    Element out = div().flex_row().items_center().gap(4);
    out.child(look::icon_button(ui, "PanelLeft", "Hide the side bar", [this] { change_to("side bar"); }));
    out.child(look::icon_button(ui, "Terminal", "Show the terminal", [this] { change_to("terminal"); }, true));
    Element changes = look::icon_button(ui, "BranchCompare", "Changes, 3 files", [this] { change_to("changes"); });
    out.child(changes.child(look::badge("3")));
    Element problems = look::icon_button(ui, "AlertTriangle", "Problems, 128", [this] { change_to("problems"); }, true);
    out.child(problems.child(look::badge("99+")));
    out.child(look::icon_button(ui, "Save", "Nothing to save", {}));
    out.child(div().w(px(14))).child(look::key_cap("Ctrl K")).child(look::key_cap("Ctrl Shift P"));
    Element raised = div().flex_row().items_center().gap(6).px(8).h(px(32)).rounded(8).bg(look::tokens().raise);
    out.child(raised.child(look::label("Take it", look::tokens().soft, 12)).child(look::key_cap("Tab", true)));
    return out;
}

inline bamboo::Element WidgetPage::choices(bamboo::Ui& ui) {
    using namespace bamboo;
    Element boxes = div().flex_col();
    boxes.child(look::check_box(ui, m_first, "Suggestions while typing", [this](bool on) { m_first = on; platform::repaint(); }));
    boxes.child(look::check_box(ui, m_second, "Format when a file is saved", [this](bool on) { m_second = on; platform::repaint(); }));
    Element out = div().flex_row().items_center().gap(28).child(std::move(boxes));
    out.child(look::choice(ui, {"As the desktop", "Dark", "Light"}, m_choice, [this](int at) { m_choice = at; platform::repaint(); }));
    return out;
}

inline bamboo::Element WidgetPage::fields(bamboo::Ui& ui) {
    using namespace bamboo;
    const auto into = [](std::string& place) { return [&place](const std::string& text) { place = text; platform::repaint(); }; };
    Element left = div().flex_col().gap(10).w(px(300)).shrink(0);
    left.child(look::field(ui, {.key = "search", .value = m_search, .hint = "Find in all files", .icon = "Search",
                                .change = into(m_search), .clears = true}));
    left.child(look::field(ui, {.key = "empty", .value = m_empty, .hint = "Name of the new file", .change = into(m_empty),
                                .enter = [this] { change_to("made " + m_empty); }}));
    left.child(look::field(ui, {.key = "long", .value = m_long, .change = into(m_long)}));
    left.child(look::field(ui, {.key = "wrong", .value = "basket.py", .problem = "There is a file with this name already"}));
    Element right = div().flex_col().gap(10).grow().min_w(px(0));
    right.child(look::field(ui, {.key = "message", .value = m_message, .hint = "What did you change?", .many_lines = true, .height = 80,
                                 .change = into(m_message), .enter = [this] { change_to("commit: " + m_message); }}));
    right.child(look::progress_line(0.4f)).child(look::progress_line(-1));
    return div().flex_row().gap(20).child(std::move(left)).child(std::move(right));
}

inline bamboo::Element WidgetPage::openers(bamboo::Ui& ui) {
    using namespace bamboo;
    Element out = div().flex_row().items_center().gap(8);
    out.child(look::button(ui, {.words = "Menu", .click = [this, &ui] {
        const PointerPosition at = ui.pointer_position();
        look::open_menu(at.x, at.y, menu());
    }}));
    out.child(look::button(ui, {.words = "Question", .click = [this] { look::ask(rename()); }}));
    out.child(look::button(ui, {.words = "Risky question", .click = [this] {
        look::ask({.title = "Delete 3 files?", .body = "They go to the trash of your computer. You can get them back from there.",
                   .answers = {{.words = "Cancel"}, {.words = "Delete", .main = true, .click = [this] { change_to("deleted"); }, .risky = true}}});
    }}));
    out.child(look::button(ui, {.words = "Message", .click = [] { look::say("Saved 3 files"); }}));
    out.child(look::button(ui, {.words = "Problem", .click = [] {
        look::say("This file cannot be written: /etc/hosts belongs to somebody else. It is still open here.", true);
    }}));
    out.child(look::button(ui, {.words = "Message with a button", .click = [this] {
        look::say_with_action("Undid the changes in prices.py", false, "Get them back", [this] { change_to("got back"); });
    }}));
    out.child(look::label(m_last, look::tokens().faint));
    return out;
}

inline bamboo::Element WidgetPage::build(bamboo::Ui& ui) {
    using namespace bamboo;
    Element page = div().flex_col().grow().min_w(px(0)).gap(22).p(24).bg(look::tokens().slab);
    page.child(buttons(ui)).child(signs(ui)).child(choices(ui)).child(fields(ui)).child(openers(ui));
    Element empty = div().flex_col().grow().min_h(px(0)).rounded(10).border(1, look::tokens().line);
    empty.child(look::empty_state(ui, "BranchCompare", "This folder has no history yet. Start one to see what you change and to go back.",
                                  {.words = "Start a history", .click = [this] { change_to("history"); }}));
    page.child(std::move(empty));
    return div().flex_row().grow().min_h(px(0)).bg(look::tokens().frame).child(side(ui)).child(std::move(page));
}

} // namespace guoi::test
