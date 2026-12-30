// The folders with programs that the user's shell knows, from the start on.
#include "platform/shell.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"

#include <unistd.h>

#include <optional>
#include <utility>

namespace guoi::settings {

void learn_program_folders() {
    // Started in a terminal we got everything its shell knows.
    if (::isatty(STDIN_FILENO) == 1) return;
    if (const std::string& last = remembered().program_folders; !last.empty()) platform::set_program_folders(last);
    platform::in_background([] { return platform::ask_shell_for_folders(); }, [](std::optional<std::string> found) {
        if (!found || *found == remembered().program_folders) return;
        platform::set_program_folders(*found);
        remembered().program_folders = std::move(*found);
        save_remembered();
    });
}

} // namespace guoi::settings
