// The rows of a screen as one text, each with "|" behind it, without the empty
// ones at the end.
#pragma once

#include "terminal/screen.hpp"

#include <cstdint>
#include <string>

namespace guoi::test {

inline std::string rows(const terminal::Screen& screen, std::int64_t from) {
    std::string out;
    for (auto number = from; number < screen.end_row(); ++number) out += terminal::text_of(screen.row(number)) + "|";
    while (out.ends_with("||")) out.pop_back();
    return out;
}

inline std::string on_screen(const terminal::Screen& screen) { return rows(screen, screen.screen_row()); }
inline std::string everything(const terminal::Screen& screen) { return rows(screen, screen.first_row()); }

} // namespace guoi::test
