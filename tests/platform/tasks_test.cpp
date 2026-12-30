#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <atomic>

using namespace guoi::platform;

TEST_CASE("work that ended before the window was there is told once it is") {
    settle();
    bool told = false;
    in_background([] { return 7; }, [&told](int answer) { told = answer == 7; });
    on_window([] {});
    std::atomic<int> woken = 0; // a helper thread may wake the window, too
    set_window_hooks({[&woken] { ++woken; }, {}, {}});
    CHECK(woken >= 1);
    settle();
    CHECK(told);
    set_window_hooks({});
}
