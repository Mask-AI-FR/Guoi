// What stands where the code will be while nothing is open.
#pragma once

#include "window/shown_keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <vector>

namespace guoi::window {

struct Welcome {
    std::vector<std::string> folders; // opened before, the newest first
    const ShownKeys& keys;
    std::function<void()> open;
    std::function<void()> new_file;
    std::function<void(const std::string& folder)> open_folder;
};
[[nodiscard]] bamboo::Element welcome_page(bamboo::Ui& ui, const Welcome& welcome);

// A folder is open and no file yet.
[[nodiscard]] bamboo::Element no_file_page(const ShownKeys& keys);

} // namespace guoi::window
