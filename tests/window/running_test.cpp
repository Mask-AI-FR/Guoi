// The Run button with real programs: what starts, when, and what the window
// makes of its output. The code of a script is on the screen as well, so what
// a script prints must not stand in it.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

namespace {

constexpr int kF5 = keys::kF1 + 4;

void open(test::WholeWindow& window, const std::string& name) {
    window.press('K', keys::kCtrl);
    window.type(name);
    window.press(keys::kEnter);
}

// Where the box around these words ends on the right: a menu, or a button in the title bar.
float end_of_the_box_around(std::string_view words) {
    constexpr float kWidestBox = 400;
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (const test::SeenText& text : test::seen_texts(frame)) {
        if (text.words != words) continue;
        bamboo::NodeId box = text.id;
        for (bamboo::NodeId next = box; next != bamboo::kInvalidNode && frame.node(next).rect.w < kWidestBox; next = frame.node(next).parent) box = next;
        return frame.node(box).rect.x + frame.node(box).rect.w;
    }
    return 0;
}

} // namespace

TEST_CASE("the menu beside Run ends where its button ends") {
    test::WholeWindow window({{"start.sh", "echo bread\n"}});
    if (!window.works()) return;
    open(window, "start.sh");
    const float button = end_of_the_box_around("Run");
    REQUIRE(button > 1000);
    window.press(kF5, keys::kCtrl);
    REQUIRE(window.shows("Another command"));
    CHECK(end_of_the_box_around("Another command") == button);
}

TEST_CASE("Run starts nothing before somebody has seen the command, and later one press is enough") {
    test::WholeWindow window({{"start.sh", "echo bread >> made.txt\n"}});
    if (!window.works()) return;
    open(window, "start.sh");
    window.press(kF5);
    CHECK(window.shows("What should Run start?"));
    window.press(keys::kEscape);
    platform::settle();
    CHECK(window.read("made.txt").empty());

    window.press(kF5);
    window.press(keys::kEnter);
    CHECK(window.soon([&] { return window.read("made.txt") == "bread\n"; }));

    // What is typed is what runs, saved or not.
    window.press('1', keys::kCtrl);
    window.press(keys::kEnd, keys::kCtrl);
    window.type("echo cake >> made.txt");
    window.press(kF5);
    CHECK(window.soon([&] { return window.read("made.txt") == "bread\nbread\ncake\n"; }));
    CHECK(window.read("start.sh") == "echo bread >> made.txt\necho cake >> made.txt");
}

TEST_CASE("Ctrl and a click on a place in the output of a program open the file there") {
    test::WholeWindow window({{"check.sh", "printf '%s:%s is wrong' prices.py 3; sleep 20\n"}, {"prices.py", "bread = 2\ncake = 4\npie = -1\n"}});
    if (!window.works()) return;
    open(window, "check.sh");
    window.press(kF5);
    window.press(keys::kEnter);
    REQUIRE(window.soon([&] { return window.shows("prices.py:3 is wrong"); }));
    const bamboo::Rect words = window.stage().place_of("prices.py:3 is wrong");
    window.stage().hold_keys(keys::kCtrl);
    window.stage().hold_pointer(words.x + 20, words.y + words.h / 2);
    window.stage().release_pointer();
    CHECK(window.soon([&] { return window.window().shown_name() == "prices.py"; }));
    window.settle();
    CHECK(window.shows("Line 3, column 1"));
}

TEST_CASE("the window does not close over a program that is still working") {
    test::WholeWindow window({{"oven.sh", "echo $((40 + 2)) loaves; sleep 20\n"}});
    if (!window.works()) return;
    open(window, "oven.sh");
    window.press(kF5);
    window.press(keys::kEnter);
    REQUIRE(window.soon([&] { return window.shows("42 loaves"); }));
    CHECK_FALSE(window.window().may_close());
    window.settle();
    CHECK(window.shows("Stop what runs in the terminal?"));
    window.click("Cancel");
    CHECK(window.shows("42 loaves"));

    // The button is "Stop" now, and after it nothing is in the way.
    CHECK(window.click("Stop"));
    CHECK(window.soon([&] { return window.window().may_close(); }));
}

TEST_CASE("the commands of the terminal are there while one sees it, and stay out of the code") {
    test::WholeWindow window({{"bread.py", "a = 1\n"}});
    if (!window.works()) return;
    open(window, "bread.py");
    window.press('J', keys::kCtrl);
    window.press('J', keys::kCtrl | keys::kShift); // a second one
    CHECK_MESSAGE(window.soon([&] { return window.shows("bakery 2"); }), window.stage().words());
    window.press('1', keys::kCtrl);
    window.press('W', keys::kCtrl | keys::kShift);
    CHECK(window.window().tab_names() == std::vector<std::string>{"bread.py"});
    CHECK(window.shows("bakery 2"));
}

TEST_CASE("Ctrl+S and Ctrl+K work at the prompt of a terminal, and stay with a program that fills it") {
    test::WholeWindow window({{"bread.py", "a = 1\n"}});
    if (!window.works()) return;
    open(window, "bread.py");
    window.type("b");
    window.press('J', keys::kCtrl);
    window.press('S', keys::kCtrl);
    CHECK(window.read("bread.py") == "ba = 1\n");
    window.press('K', keys::kCtrl);
    window.type("cake");
    CHECK(window.shows("Search “cake” in all files"));
    window.press(keys::kEscape);

    window.type("printf '\\033[?1049h'; echo full; read line"); // as vim and nano do
    window.press(keys::kEnter);
    REQUIRE(window.soon([&] { return window.shows("full") && !window.shows("1049h"); }));
    window.press('K', keys::kCtrl);
    window.type("cake");
    CHECK_FALSE(window.shows("Search “cake” in all files"));
}
