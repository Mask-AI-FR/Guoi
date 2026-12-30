// What a new window shows first: what was asked for, or else the folder of the
// last time with its tabs.
#pragma once

#include "window/session.hpp"
#include "window/window.hpp"

#include <string>
#include <vector>

namespace guoi::window {

struct Beginning {
    std::string folder; // empty = the welcome page, or only single files
    Session session;
    std::vector<std::string> files;
};
// Asks the disk, so it blocks. `before` are the folders opened before.
[[nodiscard]] Beginning find_beginning(const Start& start, const std::vector<std::string>& before);

} // namespace guoi::window
