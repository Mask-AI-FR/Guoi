#include "own_folder.hpp"
#include "sample_commands.hpp"

#include "look/widgets.hpp"
#include "settings/settings_view.hpp"
#include "settings/shortcut_list.hpp"
#include "support/stage.hpp"

#include <algorithm>
#include <string>
#include <vector>

using namespace guoi;

namespace {

bamboo::Element page(bamboo::Ui& ui) {
    bamboo::Element root = bamboo::div().flex_col().size_full();
    root.child(settings::settings_page(ui, test::sample_commands(), {}, [] { look::say("the file opens"); }));
    return root.child(look::overlays(ui));
}

// Tall enough for the whole page: nothing has to be scrolled.
constexpr int kTall = 1700;

} // namespace

TEST_CASE("a click on the settings page works at once") {
    const test::OwnFolder folder;
    look::close_overlays();
    test::Stage stage(page, 900, kTall);
    if (!stage.works()) return;
    REQUIRE(stage.click("Light"));
    CHECK(settings::current().theme == settings::Theme::light);
    CHECK(stage.click("Like the desktop"));
    CHECK(settings::current().theme == settings::Theme::system);
    CHECK(stage.click("Blue"));
    CHECK(settings::current().accent == look::Accent::blue);
    CHECK(stage.click("Close brackets and quotes"));
    CHECK_FALSE(settings::current().close_brackets);
    CHECK(stage.click("Close brackets and quotes"));
    CHECK(settings::current().close_brackets);
    CHECK(stage.click("Open the file"));
    CHECK(stage.shows("the file opens"));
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
    for (int i = 0; i < 40; ++i) {
        stage.press(keys::kTab);
        const std::string now = stage.keyboard();
        if (!stops.empty() && now == stops.front()) break;
        stops.push_back(now);
    }
    CHECK(stops.size() == 14); // the file, two choices, four for the sizes, six boxes, the search
    CHECK(std::ranges::count(stops, std::string("settings/search")) == 1);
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
