#include "support/trial.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "settings/sample_commands.hpp"
#include "settings/settings.hpp"
#include "settings/settings_view.hpp"

#include <cstdlib>
#include <filesystem>

#include <unistd.h>

// The settings page alone, with a settings file of its own that is thrown away.
int main() {
    const auto folder = std::filesystem::temp_directory_path() / ("guoi-settings-trial-" + std::to_string(::getpid()));
    ::setenv("XDG_CONFIG_HOME", (folder / "config").c_str(), 1);
    ::setenv("XDG_STATE_HOME", (folder / "state").c_str(), 1);
    guoi::settings::load();
    // GUOI_LIGHT=1 opens it in light colours.
    if (std::getenv("GUOI_LIGHT")) guoi::settings::change([](guoi::settings::Settings& now) { now.theme = guoi::settings::Theme::light; });
    const auto follow = [](const guoi::settings::Settings& now) { guoi::look::choose(guoi::settings::shade(), now.accent); };
    guoi::settings::listen(follow);
    bool first = true;
    const int result = guoi::test::run_trial({.build = [&](bamboo::Ui& ui) {
        if (first) follow(guoi::settings::current()); // run_trial() starts dark
        first = false;
        return guoi::settings::settings_page(ui, guoi::test::sample_commands(), {}, [] { guoi::look::say("Opens " + guoi::settings::file_path()); });
    }});
    guoi::settings::finish();
    std::error_code failed; // the folder is in the temporary one: left there is no harm
    std::filesystem::remove_all(folder, failed);
    return result;
}
