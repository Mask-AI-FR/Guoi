// What the user can choose, kept in ~/.config/guoi/settings.json. A missing or
// wrong value falls back to the default; keys Guoi does not know stay in the file.
#pragma once

#include "keys/keys.hpp"
#include "look/themes.hpp"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace guoi::settings {

enum class Theme { system, dark, light };

struct Settings {
    Theme theme = Theme::dark;
    std::string dark_theme = std::string(look::kDefaultDark);
    std::string light_theme = std::string(look::kDefaultLight);
    float code_size = 13;
    float terminal_size = 13;
    bool smart_help = true;       // language servers
    bool suggestions = true;      // the list while typing
    bool close_brackets = true;
    bool format_on_save = false;
    bool trim_on_save = false;    // spaces at the end of lines
    bool save_on_leave = false;   // when the window loses the keyboard
    bool check_updates = true;    // check GitHub Releases for newer versions
    // Command id -> its keys: "Ctrl+K", "Ctrl+Y Ctrl+Shift+Z", or "" for none.
    std::map<std::string, std::string> shortcuts;
    friend bool operator==(const Settings&, const Settings&) = default;
};

[[nodiscard]] const Settings& current();
// Dark or light, now. Theme::system is answered already: the desktop is asked
// in the background and the listeners run when it changes its mind.
[[nodiscard]] look::Shade shade();
// The theme id to use now: dark_theme or light_theme, following shade().
[[nodiscard]] const std::string& theme_id();
// Reads the file. Called once at the start, and when the file changes.
void load();
// An app that the desktop starts does not know every folder with programs, the
// user's shell does (platform/shell.hpp). Uses its last answer at once and asks
// again in the background. Once at the start, after load().
void learn_program_folders();
// Changes one or more values, saves, and tells every listener.
void change(const std::function<void(Settings&)>& edit);
void listen(std::function<void(const Settings&)> listener);
[[nodiscard]] std::string file_path();
// For the moment the window gets the keyboard back: somebody may have changed
// the file with another program, or the desktop from dark to light.
void check_again();
// Waits until everything is written. The last thing before the app ends.
void finish();

// The same commands with the keys the user has chosen for them.
[[nodiscard]] std::vector<keys::Command> with_own_keys(std::vector<keys::Command> commands);

// Things Guoi remembers by itself: not choices, so they live in another file.
struct Remembered {
    std::vector<std::string> folders; // opened before, newest first
    int width = 1280;
    int height = 800;
    bool maximized = false; // then the size above is the one to go back to
    float side_width = 240;
    float panel_height = 240;
    bool light_desktop = false; // its last answer, so a start has the right colours at once
    bool changes_side_by_side = true; // differences in two columns where there is room for them
    std::string program_folders; // the last answer of the user's shell
    std::vector<std::string> invited; // language servers Guoi has spoken of once, by id
};
[[nodiscard]] Remembered& remembered();
// In the background; finish() waits for it.
void save_remembered();
void finish_remembered();

} // namespace guoi::settings
