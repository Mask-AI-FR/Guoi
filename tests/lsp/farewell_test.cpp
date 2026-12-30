#include "lsp/farewell.hpp"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

using namespace guoi::lsp;
using namespace std::chrono_literals;

TEST_CASE("the end of the app waits for what is still leaving") {
    const auto gone = std::make_shared<std::atomic<int>>(0);
    for (const auto time : {10ms, 50ms}) {
        on_its_own([gone, time] {
            std::this_thread::sleep_for(time);
            ++*gone;
        });
    }
    wait_for_farewells();
    CHECK(*gone == 2);
}

TEST_CASE("something that does not want to leave holds the app only for a moment") {
    const auto stays = std::make_shared<std::atomic<bool>>(true);
    on_its_own([stays] {
        while (*stays) std::this_thread::sleep_for(5ms);
    });
    const auto before = std::chrono::steady_clock::now();
    wait_for_farewells();
    CHECK(std::chrono::steady_clock::now() - before < 5s);
    *stays = false;
}
