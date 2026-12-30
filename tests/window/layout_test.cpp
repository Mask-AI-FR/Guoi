#include "window/layout.hpp"

#include <doctest/doctest.h>

#include <initializer_list>

using guoi::window::Layout;
using guoi::window::fitted;
using guoi::window::title_room;

TEST_CASE("the side bar keeps the width it was given while there is room") {
    Layout layout;
    layout.side_width = 320;
    CHECK(fitted(layout, 1280, 800).side_width == 320);
    CHECK(fitted(layout, 560, 800).side_width < 300);
    CHECK(fitted(layout, 1280, 800).side_width == 320);
}

TEST_CASE("the terminal never covers the code") {
    Layout layout;
    layout.terminal_height = 2000;
    const float height = fitted(layout, 1280, 800).terminal_height;
    CHECK(height < 800 - 46 - 40 - 29 - 100);
    CHECK(fitted(layout, 1280, 320).terminal_height >= 90);
}

TEST_CASE("the title bar gives up its shortcut first and the search box last") {
    const Layout layout;
    const auto wide = title_room(1280, layout);
    CHECK((wide.search_shortcut && wide.run_word && wide.search == 296));
    CHECK(wide.search_words == "Find a file, some text, a command");
    const auto small = title_room(700, layout);
    CHECK_FALSE(small.search_shortcut);
    CHECK(small.search_words == "Find a file, some text, a command");
    // A third of a usual screen, as tiling desktops give it.
    CHECK(title_room(632, layout).search_words == "Find anything");
    CHECK(title_room(520, layout).search_words == "Find");
    CHECK(title_room(480, layout).search == 0);
}

TEST_CASE("nothing in the title bar overlaps at any width") {
    for (float width = 480; width < 1600; width += 7) {
        for (const bool side : {true, false}) {
            Layout layout;
            layout.side = side;
            const Layout fits = fitted(layout, width, 600);
            const auto room = title_room(width, fits);
            const float run = room.run_word ? 96 : 62;
            CAPTURE(width);
            CHECK(room.name + room.search + run + 106 <= width);
        }
    }
}
