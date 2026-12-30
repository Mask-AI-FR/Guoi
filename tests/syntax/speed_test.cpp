// A big file must feel like a small one. Measured in processor time: other
// programs on the computer then change nothing about the result.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

namespace {

double milliseconds_of(clockid_t clock) {
    timespec now{};
    clock_gettime(clock, &now);
    return static_cast<double>(now.tv_sec) * 1e3 + static_cast<double>(now.tv_nsec) / 1e6;
}

// 100,000 lines of Python.
std::string many_lines() {
    std::string out;
    for (int i = 0; i < 10'000; ++i) {
        const std::string number = std::to_string(i);
        out += "class Item" + number + ":\n    price: int = " + number + "  # in cents\n\n    def cost(self, quantity: int = 1) -> int:\n" +
               "        \"\"\"Price of this line.\"\"\"\n        if quantity > " + number + ":\n            return self.price * quantity\n" +
               "        return round(self.price * 0.9)\n\nlimit_" + number + " = [Item" + number + "().cost(n) for n in range(10)]\n";
    }
    return out;
}

} // namespace

TEST_CASE("100,000 lines of Python: colours at once where somebody looks, and typing stays light") {
    File warm("python", "a = 1\n"); // the parser itself is loaded once per language
    platform::settle();

    const std::string text = many_lines();
    const double opened = milliseconds_of(CLOCK_PROCESS_CPUTIME_ID);
    File file("python", text);
    CHECK(file.text.line_count() > 100'000);
    // Somebody jumps into the middle while the file is still being read.
    constexpr int kLooking = 50'000;
    while (file.colours.line(kLooking).empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        platform::run_window_tasks();
    }
    const double first_colours = milliseconds_of(CLOCK_PROCESS_CPUTIME_ID) - opened;
    CHECK(file.kind(kLooking, "class") == Kind::keyword);
    CHECK(first_colours < 150);
    platform::settle();
    CHECK(file.colours.symbols().size() == 20'000);

    std::vector<double> keys;
    for (int i = 0; i < 40; ++i) {
        const int line = kLooking + 1 + i * 10; // "    price: int = ..."
        const std::size_t at = file.text.line_end(line);
        const double pressed = milliseconds_of(CLOCK_THREAD_CPUTIME_ID);
        file.edit(at, 0, "s");
        (void)file.colours.line(line);
        double key = milliseconds_of(CLOCK_THREAD_CPUTIME_ID) - pressed;
        for (int wait = 0; wait < 10; ++wait) {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            const double woken = milliseconds_of(CLOCK_THREAD_CPUTIME_ID);
            platform::run_window_tasks();
            key += milliseconds_of(CLOCK_THREAD_CPUTIME_ID) - woken;
        }
        keys.push_back(key);
    }
    std::ranges::sort(keys);
    MESSAGE("first colours after " << first_colours << " ms of work, a key costs the window " << keys[keys.size() / 2] << " ms, at most "
                                   << keys.back() << " ms");
    CHECK(keys[keys.size() / 2] < 2);
    platform::settle();
    CHECK(file.kind(kLooking + 1, "# in centss") == Kind::comment);
}
