// What is on the screen and what lies under a point, read from the drawn view.
// Only stage.cpp uses it.
#pragma once

#include <bamboo/core/frame.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace guoi::test {

struct SeenText {
    bamboo::NodeId id = bamboo::kInvalidNode;
    std::string words;
};

// Every text a person can see, top to bottom in the order of the view.
[[nodiscard]] std::vector<SeenText> seen_texts(const bamboo::Frame& frame);
// The topmost element at a point; layers and clipping count.
[[nodiscard]] bamboo::NodeId element_at(const bamboo::Frame& frame, float x, float y);
[[nodiscard]] bamboo::NodeId element_named(const bamboo::Frame& frame, std::string_view key);

} // namespace guoi::test
