// The line at the bottom. Every part of it is also a button that leads to
// where one can do something about it.
#pragma once

#include <bamboo/core/app.hpp>

#include <functional>
#include <limits>
#include <optional>
#include <string>

namespace guoi::window {

struct StatusPart {
    std::string words;
    std::string icon;
    std::string tip;
    std::function<void(float x)> click; // where the part starts, for a menu above it
    float room = std::numeric_limits<float>::max(); // for the words; longer ones end in dots
};
// From left to right. What has nothing to say is not there.
struct StatusBar {
    std::optional<StatusPart> branch;
    std::optional<StatusPart> changes;
    std::optional<StatusPart> problems;
    std::optional<StatusPart> smart_help; // such as "Get smart help for Python"
    std::optional<StatusPart> place;      // of the caret
    std::optional<StatusPart> language;
};
// In a narrow window the less important parts give way, each as a whole: half
// a word at the edge helps nobody.
[[nodiscard]] bamboo::Element status_bar(bamboo::Ui& ui, StatusBar bar);

} // namespace guoi::window
