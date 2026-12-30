// The user's shell: which one it is, and in which folders it finds programs.
//
// An app that the desktop starts does not know what the user added in the
// files of the shell (~/.zshrc and others), such as ~/.cargo/bin: "cargo" then
// works in a terminal and nowhere else. So Guoi asks the shell, once.
#pragma once

#include <optional>
#include <string>

namespace guoi::platform {

struct Shell {
    std::string path; // "/usr/bin/zsh"
    std::string name; // "zsh"
};

// The one the user chose, or one that is always there.
[[nodiscard]] Shell users_shell();

// Where programs are looked for, by run(), Process and find_program(): PATH,
// until somebody knows better. The form is that of PATH. A folder without its
// whole path, such as "." or "node_modules/.bin", does not count for them: it
// would be one of the project they work in, which can be a stranger's.
[[nodiscard]] std::string program_folders();
void set_program_folders(std::string folders);

// Starts the shell the way a terminal does and asks it. Takes as long as the
// user's own files take, five seconds at most: only from a helper thread.
// Nothing when there was no useful answer.
[[nodiscard]] std::optional<std::string> ask_shell_for_folders();

} // namespace guoi::platform
