// The column on the left: four buttons, and what the chosen one shows.
#pragma once

#include "window/layout.hpp"
#include "window/shown_keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>

namespace guoi::window {

struct SideBar {
    SideView view = SideView::files;
    float width = kSideWidth;
    int changes = 0;
    int problems = 0;
    const ShownKeys& keys;
    std::function<void(SideView)> choose;
    std::function<bamboo::Element()> build; // the chosen view
};
[[nodiscard]] bamboo::Element side_bar(bamboo::Ui& ui, const SideBar& bar);

} // namespace guoi::window
