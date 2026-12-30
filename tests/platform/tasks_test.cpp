#include "platform/tasks.hpp"

#include <doctest/doctest.h>

using namespace guoi::platform;

TEST_CASE("work that ended before the window was there is told once it is") {
    settle();
    bool told = false;
    in_background([] { return 7; }, [&told](int answer) { told = answer == 7; });
    on_window([] {});
    int woken = 0;
    set_window_hooks({[&woken] { ++woken; }, {}, {}});
    CHECK(woken >= 1);
    settle();
    CHECK(told);
    set_window_hooks({});
}
