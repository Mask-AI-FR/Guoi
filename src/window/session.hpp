// How a folder looked the last time: its tabs, the places in them, the sizes.
// One small file per folder, in Guoi's own state folder and never in the
// project, so nothing from outside can put a command here.
#pragma once

#include "text/text.hpp"
#include "window/layout.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

struct SessionTab {
    std::string path;
    bool guest = false;
    text::Range at;
    int top = -1; // the first line on screen; -1: wherever `at` is
};

// What Run starts. Nothing of it is set until somebody said yes.
struct RunChoice {
    std::string command;
    bool open_file = false; // whatever file is on screen, instead of the command
    [[nodiscard]] bool made() const { return open_file || !command.empty(); }
};

struct Session {
    std::vector<SessionTab> tabs;
    int shown = 0; // which of the tabs
    std::optional<Layout> layout; // nothing: this folder was never open before
    std::vector<std::string> lately; // files, the newest first
    RunChoice run;
};

[[nodiscard]] std::filesystem::path session_file(const std::filesystem::path& state_folder, const std::string& root);

// Blocks. A missing or damaged file gives an empty session; tabs of files that
// are gone are left out.
[[nodiscard]] Session read_session(const std::filesystem::path& file);
// Fails open: without the file the folder opens like the first time.
void write_session(const std::filesystem::path& file, const Session& session);

} // namespace guoi::window
