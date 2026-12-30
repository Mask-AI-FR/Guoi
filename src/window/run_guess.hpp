// How a project or a file is started: a guess from what lies in the folder.
// It is only ever a proposal. The user sees the command and says yes first.
#pragma once

#include <string>
#include <vector>

namespace guoi::window {

struct RunGuess {
    std::string command;    // for a shell, in the folder of the project
    std::string from;       // "package.json", for the menu
    bool open_file = false; // starts the file on screen, not the project
};

// The best guess first. `file` is the one on screen, or empty. `build_folder`
// is where programs made from a single file go. Blocks: helper threads only.
[[nodiscard]] std::vector<RunGuess> guess_run(const std::string& root, const std::string& file, const std::string& build_folder);

// One word for a shell. Names come from the project and may hold anything.
[[nodiscard]] std::string shell_word(const std::string& word);

} // namespace guoi::window
