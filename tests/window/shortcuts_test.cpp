// The keys somebody chose in the settings, in the whole window.
#include "whole_window.hpp"
#include "window/shown_keys.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>

using namespace guoi;

namespace {

using Names = std::vector<std::string>;

void write_settings(const std::string& text) {
    const std::filesystem::path file = settings::file_path();
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
    settings::load();
}

} // namespace

TEST_CASE("a shortcut of the user takes the place of the usual one, in the keyboard and in what is shown") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    CHECK(window.shows("Ctrl K"));
    write_settings(R"({"shortcuts": {"file.new": "Ctrl+Alt+N", "go.anything": "Alt+F"}})");
    window.settle();
    INFO(window.stage().words());
    CHECK(window.shows("Alt F"));
    CHECK_FALSE(window.shows("Ctrl K"));
    window.press('N', keys::kCtrl);
    CHECK(window.window().tab_names().empty());
    window.press('N', keys::kCtrl | keys::kAlt);
    CHECK(window.window().tab_names() == Names{"New file"});
}

TEST_CASE("a command without keys can still be found by its name") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    write_settings(R"({"shortcuts": {"file.new": ""}})");
    window.press('N', keys::kCtrl);
    CHECK(window.window().tab_names().empty());
    window.press('P', keys::kCtrl | keys::kShift);
    window.type("new file");
    window.press(keys::kEnter);
    CHECK(window.window().tab_names() == Names{"New file"});
}

TEST_CASE("a key that is held down a little too long does not close what it opened") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press('K', keys::kCtrl);
    for (int i = 0; i < 3; ++i) window.stage().press_again('K', keys::kCtrl);
    window.type("cake");
    CHECK(window.shows("Search “cake” in all files"));
    window.press('K', keys::kCtrl); // pressed anew it closes the list
    CHECK_FALSE(window.shows("Search “cake” in all files"));
}

TEST_CASE("a mistake in the file of settings takes no shortcut away") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    write_settings(R"({"shortcuts": {"file.new": "Ctrl+Banana"}})");
    window.press('N', keys::kCtrl);
    CHECK(window.window().tab_names() == Names{"New file"});
}

TEST_CASE("the settings list the commands of a text although none is open") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press(',', keys::kCtrl);
    CHECK(window.window().tab_names() == Names{"Settings"});
    window.stage().resize(1280, 6000); // the whole page at once
    window.settle();
    INFO(window.stage().words());
    for (const std::string_view command : {"Save", "Go to definition", "Show suggestions", "Next change", "Commit"}) CHECK(window.shows(command));
}

TEST_CASE("the settings have the keyboard as soon as they open") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press(',', keys::kCtrl);
    REQUIRE(window.shows("Guoi Dark"));
    for (int i = 0; i < 3; ++i) window.press(keys::kPageDown);
    INFO(window.stage().words());
    CHECK_FALSE(window.shows("Guoi Dark"));
}

TEST_CASE("keys are shown the way people read them") {
    keys::Command save;
    save.id = "file.save";
    save.chords = keys::chords({"Ctrl+Shift+S", "F2"});
    keys::Command quiet;
    quiet.id = "quiet";
    const window::ShownKeys shown({save, quiet});
    CHECK(shown.of("file.save") == "Ctrl Shift S");
    CHECK(shown.tip("Save", "file.save") == "Save (Ctrl Shift S)");
    CHECK(shown.tip("Quiet", "quiet") == "Quiet");
    CHECK(shown.of("nothing").empty());
}
