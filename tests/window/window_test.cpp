// The whole window, used like a person does, without a screen.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <thread>

using namespace guoi;

namespace {

const test::WholeWindow::Files kBakery = {{"main.py", "print(1)\n"},
                                          {"shop/orders.py", "def total(order):\n    return 2\n"},
                                          {"shop/prices.py", "flour = 3\n"},
                                          {"web/orders.py", "# the page\n"}};

constexpr int kCtrlShift = keys::kCtrl | keys::kShift;

void open(test::WholeWindow& window, std::string_view typed) {
    window.press('K', keys::kCtrl);
    window.type(typed);
    window.press(keys::kEnter);
}

} // namespace

TEST_CASE("a tab is as wide as what it shows of a long name") {
    const std::string name = "a_very_long_name_that_somebody_gave_to_a_file_with_every_word_of_what_it_does_in_it.py";
    test::WholeWindow window({{name, "print(1)\n"}, {"b.py", ""}});
    if (!window.works()) return;
    open(window, "a_very_long");
    open(window, "b.py");
    REQUIRE(window.window().tab_names() == std::vector<std::string>{name, "b.py"});
    window.press('K', keys::kCtrl);
    window.press(keys::kEscape);
    float first = 0;
    float second = 0;
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (const test::SeenText& text : test::seen_texts(frame)) {
        const bamboo::Rect place = frame.node(text.id).rect;
        if (place.x < 240 || place.y > 90) continue; // only the row of tabs
        if (text.words == name) first = place.x;
        if (text.words == "b.py") second = place.x;
    }
    REQUIRE(first > 0);
    CHECK(second - first > 200);
    CHECK(second - first < 330); // the name, the ends of both tabs, the icon
}

// ── Finding ────────────────────────────────────────────────────────────────

TEST_CASE("Ctrl+K finds a file, Enter opens it and the keyboard is in the text") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    window.press('K', keys::kCtrl);
    window.type("prices");
    CHECK(window.shows("prices.py"));
    CHECK(window.shows("Search “prices” in all files"));
    window.press(keys::kEnter);
    CHECK(!window.shows("Search “prices” in all files"));
    CHECK(window.shows("Line 1, column 1"));
    window.type("x");
    CHECK(window.shows("Line 1, column 2"));
}

TEST_CASE("the list that finds everything opens over the search box, in a narrow window over the whole width") {
    const auto starts_at = [](int width) {
        test::WholeWindow window({{"main.py", "print(1)\n"}}, width, 800);
        if (!window.works()) return -1.0F;
        window.press('K', keys::kCtrl);
        return window.stage().place_of("Type a few letters of a file, a command or some text").x;
    };
    const float in_half_a_screen = starts_at(954);
    if (in_half_a_screen < 0) return;
    CHECK(in_half_a_screen > 240);
    const float in_a_third = starts_at(634);
    CHECK(in_a_third > 0);
    CHECK(in_a_third < 40);
}

TEST_CASE("a line after the name opens the file there, and : goes to a line") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "shop/orders.py:2");
    CHECK(window.shows("Line 2, column 1"));
    open(window, ":1");
    CHECK(window.shows("Line 1, column 1"));
}

TEST_CASE("the column counts what a person sees as one sign") {
    test::WholeWindow window({{"words.txt", "cre\u0301me \u2764\uFE0F 😀 x"}});
    if (!window.works()) return;
    open(window, "words");
    window.press(keys::kEnd);
    CHECK(window.shows("Line 1, column 12"));
    window.press(keys::kLeft);
    CHECK(window.shows("Line 1, column 11"));
    window.press(keys::kHome);
    for (int i = 0; i < 3; ++i) window.press(keys::kRight);
    CHECK(window.shows("Line 1, column 4"));
}

TEST_CASE("Escape closes the list and gives the keyboard back to the text") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    const std::string before = window.stage().keyboard();
    window.press('P', kCtrlShift);
    CHECK(window.stage().keyboard() != before);
    CHECK(window.shows("New file"));
    window.press(keys::kEscape);
    CHECK(!window.shows("New file"));
    CHECK(window.stage().keyboard() == before);
}

TEST_CASE("while the list is open other shortcuts wait") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    window.press('K', keys::kCtrl);
    window.press('N', keys::kCtrl);
    CHECK(!window.shows("New file"));
    window.press('K', keys::kCtrl);
    window.press('N', keys::kCtrl);
    CHECK(window.shows("New file"));
}

// ── Tabs ───────────────────────────────────────────────────────────────────

TEST_CASE("a click in the tree looks at a file, the second click keeps it") {
    test::WholeWindow window({{"a.txt", "a\n"}, {"b.txt", "b\n"}, {"c.txt", "c\n"}});
    if (!window.works()) return;
    auto& tabs = window.window();
    window.click("a.txt");
    window.click("b.txt");
    CHECK(tabs.tab_names() == std::vector<std::string>{"b.txt"});
    // The name is on screen twice now; the row in the tree is the first.
    window.click_in_side_bar("b.txt");
    window.click_in_side_bar("c.txt");
    CHECK(tabs.tab_names() == std::vector<std::string>{"b.txt", "c.txt"});
}

TEST_CASE("tabs close, come back and go round") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    auto& tabs = window.window();
    open(window, "main");
    open(window, "prices");
    open(window, "shop/orders.py");
    CHECK(tabs.tab_names() == std::vector<std::string>{"main.py", "prices.py", "orders.py"});
    window.press('W', keys::kCtrl);
    CHECK(tabs.tab_names() == std::vector<std::string>{"main.py", "prices.py"});
    window.press('T', kCtrlShift);
    CHECK(tabs.tab_names() == std::vector<std::string>{"main.py", "prices.py", "orders.py"});
    window.press(keys::kTab, keys::kCtrl);
    CHECK(tabs.shown_name() == "main.py");
    window.press(keys::kTab, kCtrlShift);
    CHECK(tabs.shown_name() == "orders.py");
}

TEST_CASE("the folder stands beside a name that two tabs have") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "shop/orders.py");
    open(window, "web/orders.py");
    const std::string words = window.stage().words();
    CHECK(words.find("orders.py\nshop\n") != std::string::npos);
    CHECK(words.find("orders.py\nweb\n") != std::string::npos);
}

// ── Saving and leaving ─────────────────────────────────────────────────────

TEST_CASE("Ctrl+S writes the text on screen") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    window.type("a = 1 ");
    CHECK(window.read("main.py") == "print(1)\n");
    window.press('S', keys::kCtrl);
    CHECK(window.read("main.py") == "a = 1 print(1)\n");
}

TEST_CASE("closing a tab with unsaved words asks, and every answer is kept to") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    window.type("x");
    window.press('W', keys::kCtrl);
    REQUIRE(window.shows("Save main.py?"));
    window.click("Cancel");
    CHECK(window.window().tab_names().size() == 1);
    window.press('W', keys::kCtrl);
    window.click("Do not save");
    CHECK(window.window().tab_names().empty());
    CHECK(window.read("main.py") == "print(1)\n");

    open(window, "main");
    window.type("y");
    window.press('W', keys::kCtrl);
    window.click("Save");
    CHECK(window.window().tab_names().empty());
    CHECK(window.read("main.py") == "yprint(1)\n");
}

TEST_CASE("the window does not close over unsaved words") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    CHECK(window.window().may_close());
    window.type("x");
    CHECK_FALSE(window.window().may_close());
    window.settle();
    CHECK(window.shows("Save main.py?"));
    window.click("Save");
    CHECK(window.window().may_close());
    CHECK(window.read("main.py") == "xprint(1)\n");
}

TEST_CASE("the folder comes back with its tabs and the places in them") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "shop/orders.py:2");
    open(window, "main");
    window.press(keys::kTab, kCtrlShift);
    CHECK(window.window().may_close());
    window.start_again();
    CHECK(window.window().tab_names() == std::vector<std::string>{"orders.py", "main.py"});
    CHECK(window.window().shown_name() == "orders.py");
    CHECK(window.shows("Line 2, column 1"));
}

TEST_CASE("words that were not saved are offered again after a crash") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    window.type("precious ");
    std::this_thread::sleep_for(std::chrono::milliseconds(1050));
    window.stage().wait(1.1f);
    window.settle();
    window.crash();
    REQUIRE(window.shows("Bring back one text?"));
    window.click("Bring back");
    CHECK(window.shows("precious print(1)"));
    CHECK(window.read("main.py") == "print(1)\n");
    window.press('S', keys::kCtrl);
    CHECK(window.read("main.py") == "precious print(1)\n");
}

// ── Around the code ────────────────────────────────────────────────────────

TEST_CASE("Run asks before the first time and shows what would start") {
    test::WholeWindow window({{"package.json", R"({"scripts": {"dev": "vite"}})"}});
    if (!window.works()) return;
    window.press(keys::kF1 + 4);
    CHECK(window.stage().words().find("npm run dev") != std::string::npos);
}

TEST_CASE("nobody claims that there are no problems when nobody looked for them") {
    test::WholeWindow window({{"notes.txt", "words\n"}});
    if (!window.works()) return;
    open(window, "notes");
    CHECK(window.shows("Problems"));
    CHECK_FALSE(window.shows("No problems"));
}

TEST_CASE("suggestions do not stay over the place the keyboard went to") {
    test::WholeWindow window({{"bread.py", "flour = 1\n"}});
    if (!window.works()) return;
    open(window, "bread");
    window.press(keys::kEnd, keys::kCtrl);
    window.type("flo");
    window.stage().wait(1);
    window.settle();
    INFO(window.stage().words());
    REQUIRE(window.shows("Word in this file"));
    window.press('J', keys::kCtrl);
    CHECK_FALSE(window.shows("Word in this file"));
    window.press('1', keys::kCtrl);
    CHECK_FALSE(window.shows("Word in this file"));

    // Asked for by name, they come although the keyboard was in that list.
    window.press('P', kCtrlShift);
    window.type("show suggestions");
    window.press(keys::kEnter);
    window.stage().wait(1);
    window.settle();
    CHECK(window.shows("Word in this file"));
}

TEST_CASE("the side bar stays as wide as it was made, also in a folder that was never open") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.write("../cafe/menu.txt", "tea");
    // These words stand in the middle of the empty page beside the side bar.
    const auto middle = [&window] { return window.stage().place_of("Find a file, some text, a command").x; };
    const float usual = middle();
    window::Session before;
    before.layout = window::Layout{.side_width = window::kSideWidth + 60};
    const std::filesystem::path state = std::filesystem::path(window.root()).parent_path() / "state/guoi";
    window::write_session(window::session_file(state, window.root()), before);
    window.start_again();
    CHECK(middle() == usual + 30);
    window.press('O', keys::kCtrl);
    window.type("cafe");
    window.press(keys::kEnter);
    REQUIRE(window.shows("menu.txt"));
    CHECK(middle() == usual + 30);
}

TEST_CASE("Ctrl+B hides the side bar and brings it back") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    CHECK(window.shows("shop"));
    window.press('B', keys::kCtrl);
    CHECK(!window.shows("shop"));
    window.press('B', keys::kCtrl);
    CHECK(window.shows("shop"));
}

TEST_CASE("Ctrl+Shift+E gives the keyboard to the tree, Ctrl+B leaves it where one types") {
    test::WholeWindow window({{"apples.py", "a = 1\n"}, {"bread.py", "b = 1\n"}});
    if (!window.works()) return;
    window.press('K', keys::kCtrl);
    window.type("apples.py");
    window.press(keys::kEnter);

    window.press('E', keys::kCtrl | keys::kShift);
    window.press(keys::kDown);
    window.press(keys::kEnter);
    CHECK(window.window().tab_names() == std::vector<std::string>{"apples.py", "bread.py"});

    window.press('B', keys::kCtrl);
    window.press('B', keys::kCtrl);
    window.type("typed ");
    window.press('S', keys::kCtrl);
    CHECK(window.read("bread.py") == "typed b = 1\n");
}

TEST_CASE("Ctrl+Shift+H searches for the chosen word and asks for the new one") {
    test::WholeWindow window({{"apples.py", "apples = 1\nprint(apples)\n"}});
    if (!window.works()) return;
    window.press('K', keys::kCtrl);
    window.type("apples.py");
    window.press(keys::kEnter);
    window.press(keys::kRight, keys::kCtrl | keys::kShift);
    window.press('H', keys::kCtrl | keys::kShift);
    CHECK(window.shows("Replace with"));
    window.type("pears");
    // A search begins a moment after the last letter.
    window.stage().wait(1);
    window.settle();
    CHECK(window.shows("2 matches in 1 file"));
}

TEST_CASE("what was replaced in an open file and taken back is found again") {
    test::WholeWindow window({{"prices.py", "BREAD = 320\n"}, {"readme.md", "BREAD is good\n"}});
    if (!window.works()) return;
    // Searching and replacing go to the helper threads and back a few times.
    const auto comes = [&window](std::string_view words) {
        for (int i = 0; i < 20 && !window.shows(words); ++i) window.settle();
        return window.shows(words);
    };
    open(window, "prices.py");
    window.press('H', kCtrlShift);
    window.type("BREAD");
    window.stage().wait(1);
    REQUIRE(comes("2 matches in 2 files"));
    REQUIRE(window.click("Replace with"));
    window.type("CAKE");
    window.press(keys::kEnter, keys::kCtrl);
    window.press(keys::kEnter);
    REQUIRE(comes("Nothing left to replace"));
    CHECK(window.read("readme.md") == "CAKE is good\n");
    CHECK(window.read("prices.py") == "BREAD = 320\n"); // it is open, so it is not saved
    open(window, "prices.py");
    window.press('Z', keys::kCtrl);
    CHECK(comes("1 match in 1 file"));
}

TEST_CASE("a new tab is completely on the screen, however many there are") {
    constexpr int kTabs = 8; // twice as many as there is room for
    const auto name = [](int number) { return std::to_string(10 + number) + "_with_a_rather_long_name.txt"; };
    test::WholeWindow::Files files;
    for (int i = 0; i < kTabs; ++i) files.push_back({name(i), "words"});
    test::WholeWindow window(files);
    if (!window.works()) return;
    for (int i = 0; i < kTabs; ++i) {
        window.press('K', keys::kCtrl);
        window.type(std::to_string(10 + i));
        window.press(keys::kEnter);
        const bamboo::Rect place = window.stage().place_of(name(i));
        INFO(name(i) << " is at " << place.x << " and " << place.w << " wide");
        CHECK(place.x > 240);
        CHECK(place.x + place.w < 1280 - 10);
    }
}

TEST_CASE("Change the theme previews each theme live, Escape puts the old one back, and Enter keeps it") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    REQUIRE(look::theme_id() == "guoi-dark");

    window.press('P', kCtrlShift);
    window.type("Change the theme");
    window.press(keys::kEnter);
    REQUIRE(window.shows("MaskAI"));
    CHECK(look::theme_id() == "guoi-dark");

    // Moving down previews the next theme without saving it.
    window.press(keys::kDown);
    CHECK(look::theme_id() == "maskai");
    CHECK(settings::current().dark_theme == "guoi-dark");

    // Escape closes the list and restores the real theme.
    window.press(keys::kEscape);
    CHECK(look::theme_id() == "guoi-dark");
    CHECK(settings::current().dark_theme == "guoi-dark");

    // Typing narrows and previews; no match falls back; Enter saves the chosen one.
    window.press('P', kCtrlShift);
    window.type("Change the theme");
    window.press(keys::kEnter);
    window.type("rice");
    CHECK(look::theme_id() == "rice");
    window.type("zzz");
    CHECK(look::theme_id() == "guoi-dark");
    for (int i = 0; i < 3; ++i) window.press(keys::kBackspace);
    CHECK(look::theme_id() == "rice");
    window.press(keys::kEnter);
    CHECK(look::theme_id() == "rice");
    CHECK(settings::current().theme == settings::Theme::light);
    CHECK(settings::current().light_theme == "rice");
}
