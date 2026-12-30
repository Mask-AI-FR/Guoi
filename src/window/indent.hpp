// How the lines of a file are indented, so typing goes on the same way.
#pragma once

#include "text/text.hpp"

namespace guoi::window {

struct Indent {
    bool tabs = false;
    int size = 4;
    friend bool operator==(const Indent&, const Indent&) = default;
};

// Looks at the first lines. `usual` is the answer when they do not say.
[[nodiscard]] Indent guess_indent(const text::Text& text, Indent usual);

} // namespace guoi::window
