// A big file must feel like a small one.
#include "syntax/open_file.hpp"
#include "syntax/reader.hpp"
#include "syntax/work.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace guoi;
using syntax::Kind;
using test::kSlower;
using test::milliseconds_of;
using File = test::OpenFile;

namespace {

// 100,000 lines of Python, ten for each item. For the checkers a shorter file is
// as much work; with the long one the reader would lose its patience
// (kPatience) and do without the parser.
constexpr int kItems = 10'000 / kSlower;

std::string many_lines() {
    std::string out;
    for (int i = 0; i < kItems; ++i) {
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
    CHECK(file.text.line_count() > kItems * 10);
    // Somebody jumps into the middle while the file is still being read.
    constexpr int kLooking = kItems * 5;
    while (file.colours.line(kLooking).empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        platform::run_window_tasks();
    }
    const double first_colours = milliseconds_of(CLOCK_PROCESS_CPUTIME_ID) - opened;
    CHECK(file.kind(kLooking, "class") == Kind::keyword);
    CHECK(first_colours < 150 * kSlower);
    platform::settle();
    CHECK(file.colours.symbols().size() == kItems * 2);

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
    CHECK(keys[keys.size() / 2] < 2 * kSlower);
    platform::settle();
    CHECK(file.kind(kLooking + 1, "# in centss") == Kind::comment);
}

// A parser goes through the broken parts of a file each time it is asked.
// Somebody who only scrolls or stops typing should not wait for that.
TEST_CASE("a broken file is read once, and again only after an edit") {
    std::string source = "function f( {\n";
    for (int i = 0; i < 200; ++i) source += "  call(a, [1, 2]);\n";
    const text::Text text(source);
    syntax::Reader reader(syntax::language_by_id("javascript"));
    int asked = 0; // more than nothing means that the parser worked
    const syntax::Pause pause = [&] {
        ++asked;
        return false;
    };
    REQUIRE(reader.read(text, pause));
    CHECK(asked > 0);
    asked = 0;
    reader.follow({});
    REQUIRE(reader.read(text, pause));
    CHECK(asked == 0);
    const auto [longer, change] = text.apply({0, 0, "x"});
    reader.follow({change});
    REQUIRE(reader.read(longer, pause));
    CHECK(asked > 0);
}

TEST_CASE("a parser that took too long for a file gets another chance after some edits") {
    text::Text text("def add(a):\n    return a\n");
    syntax::Reader reader(syntax::language_by_id("python"));
    REQUIRE(reader.read(text));
    const auto edits_until_it_reads = [&] {
        int edits = 0;
        while (!reader.tree() && edits < 1000) {
            const auto [longer, change] = text.apply({text.size(), 0, "#"});
            text = longer;
            reader.follow({change});
            REQUIRE(reader.read(text));
            ++edits;
        }
        return edits;
    };
    CHECK(edits_until_it_reads() == 0);
    reader.give_up();
    CHECK(edits_until_it_reads() == 50);
    reader.give_up();
    CHECK(edits_until_it_reads() == 100);
}
