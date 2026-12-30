// The line at the bottom. Every part of it is also a button that leads to
// where one can do something about it.
#pragma once

#include <bamboo/core/app.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

struct StatusPart {
    std::string words;
    std::string icon;
    std::string tip;
    std::function<void(float x)> click; // where the part starts, for a menu above it
};
struct StatusBar {
    std::vector<StatusPart> left;
    std::vector<StatusPart> right;
    // A line of another part, such as "Get smart help for Python".
    std::function<std::optional<bamboo::Element>(bamboo::Ui&)> notice;
};
[[nodiscard]] bamboo::Element status_bar(bamboo::Ui& ui, const StatusBar& bar);

} // namespace guoi::window
