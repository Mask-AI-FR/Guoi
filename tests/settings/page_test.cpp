#include "own_folder.hpp"
#include "sample_commands.hpp"

#include "look/widgets.hpp"
#include "settings/settings_view.hpp"
#include "settings/shortcut_list.hpp"
#include "support/stage.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace guoi;

namespace {

bamboo::Element page(bamboo::Ui& ui) {
    bamboo::Element root = bamboo::div().flex_col().size_full();
    root.child(settings::settings_page(ui, test::sample_commands(), {}, [] { look::say("the file opens"); }));
    return root.child(look::overlays(ui));
}

// The part of somebody else at the end of the page. It begins with words that
// need two lines in the column, and would need one if the column were as wide as
// a big window.
bamboo::Element languages(bamboo::Ui& ui) {
    constexpr const char* kLong = "It helps with what you write, and says what is wrong before you run it. Each language needs a small program for that, which comes when you press Install.";
    bamboo::Element words = look::label(kLong, look::tokens().soft);
    bamboo::Element out = bamboo::div().flex_col().h(bamboo::px(900)).shrink(0);
    out.child(words.text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f).min_w(bamboo::px(0)));
    out.child(look::button(ui, {.words = "Install", .click = [] {}})).child(bamboo::spacer());
    return out.child(look::label("The last words", look::tokens().soft));
}

// The page as after Ctrl+comma: it has the keyboard. In a small window most of
// it has to be scrolled to.
bamboo::Element opened_page(bamboo::Ui& ui, bool& opened) {
    const settings::Extra more{"Languages", languages};
    if (!std::exchange(opened, true)) settings::focus_settings_page(ui);
    bamboo::Element root = bamboo::div().flex_col().size_full();
    root.child(settings::settings_page(ui, test::sample_commands(), {more}, [] {}));
    return root.child(look::overlays(ui));
}

// Tall enough for the whole page: nothing has to be scrolled.
constexpr int kTall = 2300;

// From a heading down to what follows it. Counted from the letters: a heading
// without enough room is less high than they are, and they stand on what follows.
float room_below(const test::Stage& stage, std::string_view heading, std::string_view next) {
    const float letters = bamboo::txt::api::measure(heading, 15).height;
    return stage.place_of(next).y - stage.place_of(heading).y - letters;
}

} // namespace

TEST_CASE("a click on the settings page works at once") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Guoi Light"));
    CHECK(settings::current().theme == settings::Theme::light);
    CHECK(stage.click("On"));
    CHECK(settings::current().theme == settings::Theme::system);
    CHECK(stage.click("Tokyo Night"));
    CHECK(settings::current().dark_theme == "tokyo-night");
    CHECK(stage.click("Close brackets and quotes"));
    CHECK_FALSE(settings::current().close_brackets);
    CHECK(stage.click("Close brackets and quotes"));
    CHECK(settings::current().close_brackets);
    CHECK(stage.click("Open settings.json"));
    CHECK(stage.shows("the file opens"));
}

TEST_CASE("every heading keeps its room, and so does the end of the page, whatever needs two lines") {
    const test::OwnFolder folder;
    look::close_overlays();
    const std::vector<std::pair<std::string, std::string>> parts = {{"Look", "Dark"}, {"Writing", "Suggestions while typing"}, {"Shortcuts", "Find a command, or keys such as Ctrl K"}, {"Languages", "It helps with what you write"}};
    for (const int width : {1280, 700}) {
        CAPTURE(width);
        bool opened = false;
        test::Stage stage([&opened](bamboo::Ui& ui) { return opened_page(ui, opened); }, width, kTall + 1000);
        if (!stage.works()) return;
        REQUIRE(stage.place_of("It helps with what you write").h > 30); // two lines
        for (const auto& [heading, next] : parts) {
            CAPTURE(heading);
            REQUIRE(stage.shows(next));
            CHECK(room_below(stage, heading, next) >= doctest::Approx(8));
        }
        stage.resize(width, 600);
        stage.press(keys::kEnd);
        const bamboo::Rect last = stage.place_of("The last words");
        CHECK(last.y + last.h == doctest::Approx(600 - 60));
    }
}

TEST_CASE("the page does not work while nobody touches it") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    stage.draw();
    const int builds = stage.builds();
    stage.wait(5);
    CHECK(stage.builds() <= builds + 1); // waiting itself draws once
}

TEST_CASE("the search finds commands by their names and by their keys") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Find a command, or keys such as Ctrl K"));
    stage.type("line");
    CHECK(stage.shows("Comment lines"));
    CHECK(stage.shows("Delete the line"));
    CHECK_FALSE(stage.shows("Save all"));
    stage.press(keys::kEscape);
    CHECK(stage.shows("Save all"));
    stage.type("ctrl shift");
    CHECK(stage.shows("Redo"));
    CHECK_FALSE(stage.shows("Save all"));
    stage.type(" nothing");
    CHECK(stage.shows("No command fits this"));
}

TEST_CASE("a command gets the keys that are pressed for it") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Sort lines"));
    CHECK(stage.shows("Press the new keys"));
    CHECK(look::overlay_open()); // the window must leave its own shortcuts alone
    stage.press('L');
    CHECK(stage.shows("Hold Ctrl or Alt with it"));
    stage.press('L', keys::kCtrl | keys::kShift);
    CHECK_FALSE(look::overlay_open());
    CHECK(settings::current().shortcuts.at("editor.sort") == "Ctrl+Shift+L");
    CHECK(stage.shows("Ctrl Shift L"));
}

TEST_CASE("Escape leaves the keys as they were, Backspace takes them away") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Save all"));
    stage.press(keys::kEscape);
    CHECK_FALSE(stage.shows("Press the new keys"));
    CHECK(settings::current().shortcuts.empty());
    REQUIRE(stage.click("Save all"));
    stage.press(keys::kBackspace);
    CHECK(settings::current().shortcuts.at("file.save_all").empty());
}

TEST_CASE("keys that belong to another command are only taken after a yes") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Sort lines"));
    stage.press('Z', keys::kCtrl | keys::kShift);
    CHECK(stage.shows("Ctrl Shift Z is taken"));
    CHECK(stage.shows("It starts \"Redo\" now"));
    REQUIRE(stage.click("Leave it there"));
    CHECK(settings::current().shortcuts.empty());
    REQUIRE(stage.click("Sort lines"));
    stage.press('Z', keys::kCtrl | keys::kShift);
    REQUIRE(stage.click("Use it here"));
    CHECK(settings::current().shortcuts.at("editor.sort") == "Ctrl+Shift+Z");
    CHECK(settings::current().shortcuts.at("editor.redo") == "Ctrl+Y"); // it keeps its other one
}

TEST_CASE("the usual keys come back, and the file forgets the others") {
    const test::OwnFolder folder;
    const auto commands = test::sample_commands();
    settings::give_keys(commands, "file.save", *keys::parse("F2"));
    CHECK(settings::shortcut_lines(commands, "save")[0].own);
    CHECK(settings::shortcut_lines(commands, "f2").size() == 1);
    settings::back_to_usual("file.save");
    CHECK(settings::current().shortcuts.empty());
    CHECK_FALSE(settings::shortcut_lines(commands, "save")[0].own);
    CHECK(folder.text().find("file.save") == std::string::npos);
}

TEST_CASE("everything on the page is reached with the keyboard") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    std::vector<std::string> stops;
    for (int i = 0; i < 60; ++i) {
        stage.press(keys::kTab);
        const std::string now = stage.keyboard();
        if (!stops.empty() && now == stops.front()) break;
        stops.push_back(now);
    }
    CHECK(stops.size() == 33); // the page, the file, three parts, 16 theme cards, Follow the desktop, four for the sizes, six boxes, the search
    CHECK(std::ranges::count(stops, std::string("settings/search")) == 1);
}

TEST_CASE("the page has the keyboard when it opens: it moves with the arrows, and Tab goes to its first control") {
    const test::OwnFolder folder;
    look::close_overlays();
    bool opened = false;
    test::Stage stage([&opened](bamboo::Ui& ui) { return opened_page(ui, opened); }, 900, 600);
    if (!stage.works()) return;
    stage.press(keys::kHome); // bamboui remembers how far another test scrolled
    const float top = stage.place_of("Guoi Dark").y;
    stage.press(keys::kDown);
    CHECK(stage.place_of("Guoi Dark").y == doctest::Approx(top - 60));
    stage.press(keys::kUp);
    CHECK(stage.place_of("Guoi Dark").y == doctest::Approx(top));
    CHECK_FALSE(stage.shows("Save when I go to another window"));
    stage.press(keys::kPageDown);
    stage.press(keys::kPageDown);
    CHECK(stage.shows("Save when I go to another window"));
    CHECK_FALSE(stage.shows("Guoi Dark"));
    stage.press(keys::kEnd);
    CHECK_FALSE(stage.shows("Save when I go to another window"));
    stage.press(keys::kHome);
    CHECK(stage.place_of("Guoi Dark").y == doctest::Approx(top));
    stage.press(keys::kTab);
    CHECK(stage.keyboard() == "look/button/Open settings.json");
    stage.press(keys::kPageDown); // no use for the button, so the page takes it
    CHECK_FALSE(stage.shows("Guoi Dark"));
}

TEST_CASE("the words under the title lead to the parts of the page") {
    const test::OwnFolder folder;
    look::close_overlays();
    bool opened = false;
    test::Stage stage([&opened](bamboo::Ui& ui) { return opened_page(ui, opened); }, 900, 600);
    if (!stage.works()) return;
    stage.press(keys::kHome);
    REQUIRE(stage.click("Shortcuts"));
    CHECK(stage.shows("Find a command, or keys such as Ctrl K"));
    CHECK(stage.place_of("Shortcuts").y < 60);
    CHECK(stage.keyboard() == "settings/search"); // typing finds a command right away
    stage.press(keys::kTab);
    stage.press(keys::kHome);
    REQUIRE(stage.click("Languages"));
    CHECK(stage.place_of("Languages").y < 60);
    CHECK(stage.keyboard() == "look/button/Install");
}

TEST_CASE("the arrows go through the list while the search keeps the keyboard") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Find a command, or keys such as Ctrl K"));
    stage.type("save");
    stage.press(keys::kDown);
    stage.press(keys::kDown);
    CHECK(stage.keyboard() == "settings/search");
    stage.press(keys::kEnter);
    CHECK(stage.shows("Press the new keys"));
    stage.press('W', keys::kCtrl | keys::kAlt);
    CHECK(settings::current().shortcuts.at("file.save_all") == "Ctrl+Alt+W");
}
