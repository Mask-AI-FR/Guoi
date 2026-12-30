// A few words in the middle of an empty area: what is the case, and what to do.
#pragma once

#include "look/widgets.hpp"

#include <string>

namespace guoi::git {

struct Message {
    std::string icon;
    std::string title;
    std::string words;
    look::Button button; // left out when it has no words
};
[[nodiscard]] bamboo::Element message_page(bamboo::Ui& ui, const Message& message);

} // namespace guoi::git
