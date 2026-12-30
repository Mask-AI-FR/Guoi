// How long somebody waits. Only on request, on a computer that is not busy:
//   guoi_window_tests -tc="speed*" --no-skip
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace guoi;

namespace {

using Clock = std::chrono::steady_clock;

float milliseconds_since(Clock::time_point start) { return std::chrono::duration<float, std::milli>(Clock::now() - start).count(); }

std::string python_file(int number, int lines) {
    std::string out;
    for (int i = 0; i < lines; i += 4) {
        const std::string name = "step_" + std::to_string(number) + "_" + std::to_string(i);
        out += "def " + name + "(order: list[Item], rate: float = 0.2) -> int:\n    \"\"\"Price of one step, in cents.\"\"\"\n";
        out += "    return sum(item.price * item.quantity for item in order) + " + std::to_string(i) + "\n\n";
    }
    return out;
}

} // namespace

TEST_CASE("speed: a click on a file shows its text" * doctest::skip()) {
    test::WholeWindow::Files files;
    for (int i = 0; i < 10; ++i) files.push_back({"file_" + std::to_string(i) + ".py", python_file(i, 2000)});
    test::WholeWindow window(files);
    if (!window.works()) return;
    std::vector<float> times;
    int most_drawings = 0;
    for (int i = 0; i < 10; ++i) {
        const std::string number = std::to_string(i);
        const auto start = Clock::now();
        window.only_click_in_side_bar("file_" + number + ".py");
        int drawings = 1;
        while (!window.shows("step_" + number + "_0") && milliseconds_since(start) < 5000) {
            if (platform::run_window_tasks() == 0) continue;
            window.stage().draw();
            ++drawings;
        }
        times.push_back(milliseconds_since(start));
        most_drawings = std::max(most_drawings, drawings);
        CHECK(window.shows("step_" + number + "_0"));
        window.settle();
    }
    std::ranges::sort(times);
    std::printf("a click until the text of 2,000 lines is on the screen: usually %.1f ms, at most %.1f ms, at most %d drawings\n",
                times[times.size() / 2], times.back(), most_drawings);
}

TEST_CASE("speed: a letter in the whole window" * doctest::skip()) {
    test::WholeWindow window({{"main.py", python_file(0, 5000)}});
    if (!window.works()) return;
    window.click_in_side_bar("main.py");
    window.press('1', keys::kCtrl); // the keyboard goes to the code
    std::vector<float> times;
    for (int i = 0; i < 100; ++i) {
        const auto start = Clock::now();
        window.stage().type("a");
        times.push_back(milliseconds_since(start));
    }
    window.settle();
    std::ranges::sort(times);
    std::printf("a letter until it is drawn: usually %.1f ms, at most %.1f ms\n", times[times.size() / 2], times.back());
}
