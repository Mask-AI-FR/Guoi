// The eyes of somebody who types: they rest on the caret. While it is well inside
// the window, neither a letter nor a step to the next letter or line is a reason
// to move the text.
#pragma once

#include "editor/hands.hpp"
#include "editor/screen.hpp"

#include <optional>
#include <string>

namespace guoi::test {

class Eyes {
public:
    // Looks at the caret before something is typed.
    Eyes(Hands& hands, const editor::Options& options);

    // And afterwards. Empty when the text stayed where it was.
    [[nodiscard]] std::string trouble();

private:
    struct Seen {
        text::Text text;
        text::Position place;
        bamboo::Rect box;
    };
    [[nodiscard]] std::optional<Seen> look(const editor::Options& options);
    // Far enough from the upper and the lower edge.
    [[nodiscard]] bool inside(float y) const;
    [[nodiscard]] bool at_the_end() const;
    [[nodiscard]] std::string up_or_down(const bamboo::Rect& now, float lines) const;
    [[nodiscard]] std::string sideways(const std::optional<bamboo::Rect>& now) const;

    Hands& m_hands;
    editor::Sizes m_sizes;
    std::optional<Seen> m_before;
};

} // namespace guoi::test
