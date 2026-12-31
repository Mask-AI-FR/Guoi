#include "own_folder.hpp"

#include "settings/desktop_shade.hpp"
#include "settings/settings_file.hpp"

#include <string>
#include <vector>

using namespace guoi;
using settings::Settings;

TEST_CASE("without a file everything has its usual value, and no file is made") {
    const test::OwnFolder folder;
    CHECK(settings::current() == Settings{});
    CHECK_FALSE(std::filesystem::exists(settings::file_path()));
}

TEST_CASE("a choice is kept and read again") {
    const test::OwnFolder folder;
    settings::change([](Settings& now) {
        now.theme = settings::Theme::light;
        now.code_size = 15;
        now.trim_on_save = true;
        now.check_updates = false;
        now.shortcuts["file.save"] = "Ctrl+Alt+S";
    });
    const Settings chosen = settings::current();
    const std::string text = folder.text();
    CHECK(text.find("//") != std::string::npos); // a new file says what it is for
    settings::load();
    CHECK(settings::current() == chosen);
    CHECK(settings::read_settings(text).settings == chosen);
}

TEST_CASE("only what changed is written, the rest of the file stays as it is") {
    const test::OwnFolder folder;
    folder.write("{\n  // mine\n  \"code_size\": 15,\n  \"from_a_newer_guoi\": [1, 2]\n}\n");
    settings::load();
    CHECK(settings::current().code_size == 15);
    settings::change([](Settings& now) { now.format_on_save = true; });
    CHECK(folder.text() == "{\n  // mine\n  \"code_size\": 15,\n  \"from_a_newer_guoi\": [1, 2],\n  \"format_on_save\": true\n}\n");
}

TEST_CASE("what somebody else wrote in the meantime is not lost") {
    const test::OwnFolder folder;
    folder.write("{\n  \"code_size\": 15\n}\n");
    settings::load();
    folder.write("{\n  \"code_size\": 15,\n  \"note\": \"new\"\n}\n");
    settings::change([](Settings& now) { now.dark_theme = "tokyo-night"; });
    CHECK(folder.text() == "{\n  \"code_size\": 15,\n  \"note\": \"new\",\n  \"dark_theme\": \"tokyo-night\"\n}\n");
}

TEST_CASE("wrong values give the usual ones and are named") {
    const settings::Reading reading = settings::read_settings(
        R"({"theme": "purple", "dark_theme": "rice", "light_theme": "dracula", "code_size": 500, "smart_help": "yes", "accent": "blue", "shortcuts": {"a": "Ctrl+", "b": "F5"}})");
    CHECK(reading.mistake.empty());
    CHECK(reading.wrong == std::vector<std::string>{"theme", "dark_theme", "light_theme", "code_size", "smart_help", "shortcuts: a"});
    Settings expected;
    expected.shortcuts["b"] = "F5";
    CHECK(reading.settings == expected);
}

TEST_CASE("old settings with accent keep working without complaints") {
    const test::OwnFolder folder;
    folder.write("{\n  \"theme\": \"dark\",\n  \"accent\": \"blue\"\n}\n");
    const settings::Reading reading = settings::read_settings(folder.text());
    CHECK(reading.mistake.empty());
    CHECK(reading.wrong.empty());
    CHECK(reading.settings.dark_theme == look::kDefaultDark);
    CHECK(reading.settings.light_theme == look::kDefaultLight);
    settings::load();
    settings::change([](Settings& now) { now.dark_theme = "maskai"; });
    CHECK(folder.text() == "{\n  \"theme\": \"dark\",\n  \"accent\": \"blue\",\n  \"dark_theme\": \"maskai\"\n}\n");
}

TEST_CASE("a file with a mistake is never written over") {
    const test::OwnFolder folder;
    const std::string broken = "{\n  \"code_size\": 15\n  \"accent\": \"blue\"\n}\n";
    folder.write(broken);
    settings::load();
    CHECK(settings::current() == Settings{});
    settings::change([](Settings& now) { now.trim_on_save = true; });
    CHECK(settings::current().trim_on_save); // it works, it is only not kept
    CHECK(folder.text() == broken);
    CHECK(settings::read_settings(broken).mistake.starts_with("line 3"));
}

TEST_CASE("listeners hear about every change, and only about changes") {
    const test::OwnFolder folder;
    static int heard = 0;
    settings::listen([](const Settings&) { ++heard; });
    heard = 0;
    settings::change([](Settings& now) { now.code_size = 17; });
    CHECK(heard == 1);
    settings::change([](Settings& now) { now.code_size = 17; });
    CHECK(heard == 1);
    settings::load();
    CHECK(heard == 1);
}

TEST_CASE("a change on the disk is seen when the window comes back") {
    const test::OwnFolder folder;
    settings::change([](Settings& now) { now.code_size = 17; });
    settings::finish();
    settings::check_again(); // our own writing is no news
    CHECK(settings::current().code_size == 17);
    folder.write("{\"code_size\": 20}");
    settings::check_again();
    CHECK(settings::current().code_size == 20);
}

TEST_CASE("a folder that cannot be written keeps the choice for now") {
    const test::OwnFolder folder;
    test::OwnFolder::put(std::filesystem::path(settings::file_path()).parent_path().string(), "a file where the folder should be");
    settings::change([](Settings& now) { now.code_size = 18; });
    settings::finish();
    CHECK(settings::current().code_size == 18);
}

TEST_CASE("the user's own keys replace the usual ones") {
    const test::OwnFolder folder;
    const std::vector<keys::Command> commands = {{.id = "file.save", .title = "Save", .chords = keys::chords({"Ctrl+S"})},
                                                 {.id = "edit.redo", .title = "Redo", .chords = keys::chords({"Ctrl+Y", "Ctrl+Shift+Z"})}};
    settings::change([](Settings& now) {
        now.shortcuts["file.save"] = "Ctrl+Alt+S F2";
        now.shortcuts["edit.redo"] = "";
    });
    const auto own = settings::with_own_keys(commands);
    CHECK(own[0].chords == keys::chords({"Ctrl+Alt+S", "F2"}));
    CHECK(own[1].chords.empty());
}

TEST_CASE("the answer of the desktop is understood") {
    CHECK(settings::shade_in("v u 1\n") == look::Shade::dark);
    CHECK(settings::shade_in("v v u 2\n") == look::Shade::light);
    CHECK(settings::shade_in("v u 0\n") == look::Shade::light);
    CHECK_FALSE(settings::shade_in("").has_value());
    CHECK_FALSE(settings::shade_in("Call failed: 12\n").has_value());
}

TEST_CASE("like the desktop starts with the last answer") {
    const test::OwnFolder folder;
    settings::change([](Settings& now) {
        now.theme = settings::Theme::system;
        now.dark_theme = "nord";
        now.light_theme = "rice";
    });
    CHECK(settings::shade() == look::Shade::dark);
    CHECK(settings::theme_id() == "nord");
    settings::remembered().light_desktop = true;
    CHECK(settings::shade() == look::Shade::light);
    CHECK(settings::theme_id() == "rice");
    settings::change([](Settings& now) { now.theme = settings::Theme::dark; });
    CHECK(settings::shade() == look::Shade::dark);
    CHECK(settings::theme_id() == "nord");
}
