// The bar at the top: the folder, the search box, Run, and the three window
// buttons. The rest of the bar moves the window.
#pragma once

#include "window/layout.hpp"

#include <bamboo/core/app.hpp>
#include <bamboo/core/window_extras.hpp>

#include <functional>
#include <optional>
#include <string>

namespace guoi::window {

struct UpdateButton {
    std::string words;
    std::string icon;
    std::string tip;
    bool accent = true; // primary solid pill when ready to act; quiet pill while busy
    std::function<void()> click;
};

struct TitleBar {
    std::string folder; // its name; empty when none is open
    TitleRoom room;
    bamboo::WindowAbilities desktop; // what it can do with a window
    bool can_run = false;
    bool running = false;
    std::string find_keys;
    std::string run_tip;
    std::string choose_tip;
    std::optional<UpdateButton> update;
    std::function<void(float x, float y)> folder_menu;
    std::function<void()> find;
    std::function<void()> run; // or stop, while it is running
    std::function<void()> run_menu;
};
[[nodiscard]] bamboo::Element title_bar(bamboo::Ui& ui, const TitleBar& bar);

// Where the Run button ends on the right; its menu ends there too.
[[nodiscard]] float run_button_end(const bamboo::Ui& ui, bamboo::WindowAbilities desktop);

} // namespace guoi::window
