#include "settings/settings.hpp"

#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "settings/desktop_shade.hpp"
#include "settings/late_file.hpp"
#include "settings/settings_file.hpp"

#include <memory>
#include <utility>

namespace guoi::settings {

namespace {

struct State {
    Settings now;
    std::vector<std::function<void(const Settings&)>> listeners;
    std::unique_ptr<LateFile> file;
    std::string mistake;         // the file is no JSON; then nothing is written over it
    bool said_not_kept = false;  // once is enough
};

State& state() {
    static State value;
    return value;
}

void say_not_kept(const std::string& reason) {
    if (std::exchange(state().said_not_kept, true)) return;
    look::say("Your choices work now but cannot be kept. settings.json: " + reason, true);
}

LateFile& file() {
    // The folder can be another one in a test.
    const std::string path = file_path();
    if (!state().file || state().file->path() != path) state().file = std::make_unique<LateFile>(path, say_not_kept);
    return *state().file;
}

void tell_everybody() {
    const auto listeners = state().listeners; // one of them may add another
    for (const auto& listener : listeners) listener(state().now);
    platform::repaint();
}

std::string complaint(const Reading& reading) {
    if (!reading.mistake.empty()) return "settings.json has a mistake in " + reading.mistake + ". The usual choices are used until it is right.";
    if (reading.wrong.size() == 1) return "settings.json: the value of \"" + reading.wrong.front() + "\" makes no sense. The usual one is used.";
    std::string names;
    for (const std::string& name : reading.wrong) names += (names.empty() ? "" : ", ") + name;
    return "settings.json: these values make no sense, the usual ones are used: " + names;
}

void follow_desktop() {
    if (state().now.theme != Theme::system) return;
    ask_desktop([](std::optional<look::Shade> answer) {
        // No answer: the last known one stays.
        const bool light = answer ? *answer == look::Shade::light : remembered().light_desktop;
        if (light == remembered().light_desktop) return;
        remembered().light_desktop = light;
        save_remembered();
        if (state().now.theme == Theme::system) tell_everybody();
    });
}

} // namespace

const Settings& current() { return state().now; }

look::Shade shade() {
    const Theme theme = state().now.theme;
    const bool light = theme == Theme::light || (theme == Theme::system && remembered().light_desktop);
    return light ? look::Shade::light : look::Shade::dark;
}

const std::string& theme_id() {
    return shade() == look::Shade::light ? state().now.light_theme : state().now.dark_theme;
}

std::string file_path() { return (platform::config_folder() / "settings.json").string(); }

void load() {
    // No file is fine: the user has not chosen anything yet.
    const platform::Result<std::string> text = file().text();
    const bool exists = file().path().empty() || platform::stamp(file().path()) != 0;
    const Reading reading = read_settings(text ? *text : std::string());
    if (!text && exists) look::say("settings.json cannot be read: " + text.reason(), true);
    if (!reading.mistake.empty() || !reading.wrong.empty()) look::say(complaint(reading), true);
    static_cast<void>(file().changed_outside()); // what it says is known now
    state().mistake = reading.mistake;
    const bool different = !(reading.settings == state().now);
    state().now = reading.settings;
    if (different) tell_everybody();
    follow_desktop();
}

void change(const std::function<void(Settings&)>& edit) {
    const Settings before = state().now;
    edit(state().now);
    if (state().now == before) return;
    // Closed: a file with a mistake is somebody's work. It is not written over.
    if (!state().mistake.empty()) {
        say_not_kept("there is a mistake in " + state().mistake);
    } else {
        const platform::Result<std::string> text = file().text();
        const std::string old = text ? *text : std::string();
        // It may have changed since it was read, for the worse.
        if (read_settings(old).mistake.empty()) file().write(changed_text(old, before, state().now));
        else say_not_kept("there is a mistake in it");
    }
    tell_everybody();
    if (before.theme != state().now.theme) follow_desktop();
}

void listen(std::function<void(const Settings&)> listener) { state().listeners.push_back(std::move(listener)); }

void check_again() {
    if (file().changed_outside()) load();
    else follow_desktop();
}

void finish() {
    if (state().file) state().file->finish();
    finish_remembered();
}

std::vector<keys::Command> with_own_keys(std::vector<keys::Command> commands) {
    for (keys::Command& command : commands) {
        const auto own = state().now.shortcuts.find(command.id);
        if (own == state().now.shortcuts.end()) continue;
        if (auto chords = keys_of(own->second)) command.chords = std::move(*chords);
    }
    return commands;
}

} // namespace guoi::settings
