#include "lsp/desk.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;
using namespace guoi::lsp;

namespace {

constexpr const char* kShop = "def price(count):\n    return count\n\nprice(2)\nwrong\ntotal = price(3)\n";

const auto kSkip = doctest::skip(!test::FakeServer::possible());

} // namespace

TEST_CASE("resting on a name explains it, and leaving it closes the card" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    const bamboo::Rect line = desk.stage().place_of("price(2)");
    REQUIRE(line.w > 0);
    desk.stage().hover(line.x + 12, line.y + line.h / 2);
    CHECK(desk.sees("What price is for."));
    CHECK(desk.stage().shows("def price(count: int) -> int"));
    CHECK(desk.view().card_shown("explanation"));
    desk.stage().hover(line.x + 500, line.y + line.h / 2);
    desk.stage().wait(1);
    CHECK_FALSE(desk.view().card_shown("explanation"));
}

TEST_CASE("a problem and the explanation share one card, which rests" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    REQUIRE(desk.until([&] { return !desk.view().marks().empty(); }));
    desk.help().on_rest({4, 0});
    CHECK(desk.sees("What wrong is for."));
    CHECK(desk.stage().shows("bad"));
    desk.stage().wait(20); // the time limits of the questions end too, and the stage draws after each
    const int builds = desk.stage().builds();
    desk.stage().wait(20);
    CHECK(desk.stage().builds() == builds);
    desk.stage().press(keys::kEscape);
    CHECK_FALSE(desk.view().card_shown("explanation"));
}

TEST_CASE("the keyboard explains too, until the caret moves on" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.view().select({{0, 6}, {0, 6}});
    desk.run("help.explain");
    CHECK(desk.sees("What price is for."));
    desk.help().on_leave(); // the pointer has nothing to do with it
    CHECK(desk.view().card_shown("explanation"));
    desk.stage().press(keys::kRight);
    CHECK_FALSE(desk.view().card_shown("explanation"));
    desk.view().select({{2, 0}, {2, 0}});
    desk.run("help.explain");
    CHECK(desk.sees("Nothing to explain here"));
}

TEST_CASE("right behind a word one means that word" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    REQUIRE(desk.until([&] { return !desk.view().marks().empty(); }));
    desk.view().select({{4, 5}, {4, 5}}); // "wrong" and the end of the line
    desk.run("help.explain");
    CHECK(desk.sees("What wrong is for."));
    CHECK(desk.stage().shows("bad"));
    desk.view().select({{3, 5}, {3, 5}}); // "price" and "("
    desk.run("help.definition");
    REQUIRE(desk.until([&] { return !desk.opened.empty(); }));
    CHECK(desk.opened.front().range == text::Range{{0, 4}, {0, 9}});
}

TEST_CASE("a name leads to its definition, and from there to its uses" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.help().on_follow({3, 2});
    REQUIRE(desk.until([&] { return !desk.opened.empty(); }));
    CHECK(desk.opened.front().path == desk.file);
    CHECK(desk.opened.front().range == text::Range{{0, 4}, {0, 9}});
    desk.view().select({{0, 6}, {0, 6}});
    desk.run("help.definition");
    REQUIRE(desk.until([&] { return !desk.choice.empty(); }));
    CHECK(desk.title == "Uses of price");
    CHECK(desk.choice.size() == 3);
    desk.view().select({{5, 2}, {5, 2}});
    desk.run("help.uses");
    CHECK(desk.sees("No other uses of total"));
    desk.run("help.definition");
    CHECK(desk.sees("No definition found"));
}

TEST_CASE("a new name is asked for and written everywhere" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.view().select({{3, 1}, {3, 1}});
    desk.run("help.rename");
    REQUIRE(desk.sees("Rename price"));
    desk.stage().type("cost");
    desk.stage().press(keys::kEnter);
    REQUIRE(desk.until([&] { return !desk.applied.empty(); }));
    REQUIRE(desk.applied.size() == 1);
    CHECK(desk.applied.front().edits.size() == 3);
    CHECK(desk.applied.front().edits.front().second == "cost");
    desk.applied.clear();
    desk.run("help.rename");
    REQUIRE(desk.sees("Rename price"));
    desk.stage().type("def");
    desk.stage().press(keys::kEnter);
    CHECK(desk.sees("def is a keyword")); // the server's own words
    CHECK(desk.applied.empty());
    desk.run("help.rename");
    REQUIRE(desk.sees("Rename price"));
    desk.stage().type("late");
    desk.stage().press(keys::kEnter);
    desk.view().insert("x"); // the places the server is about to name are wrong now
    CHECK(desk.sees("The code changed in the meantime"));
    CHECK(desk.applied.empty());
    desk.view().select({{0, 1}, {0, 1}});
    desk.run("help.rename");
    CHECK(desk.sees("This cannot be renamed"));
}

TEST_CASE("when another program changes the code behind the question for a new name, nothing is renamed" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.view().select({{3, 1}, {3, 1}});
    desk.run("help.rename");
    REQUIRE(desk.sees("Rename price"));
    desk.document.apply({{0, desk.document.text().offset({1, 0}), ""}}); // now "wrong" stands where "price" was
    desk.stage().type("cost");
    desk.stage().press(keys::kEnter);
    CHECK(desk.sees("The code changed in the meantime"));
    CHECK(desk.applied.empty());
}

TEST_CASE("a new name in several open files is told in one sentence" * kSkip) {
    test::HelpDesk desk(kShop);
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.servers().opened((desk.own.path() / "other.py").string(), desk.language, text::Text("price(3)\n"));
    desk.view().select({{3, 1}, {3, 1}});
    desk.run("help.rename");
    REQUIRE(desk.sees("Rename price"));
    desk.stage().type("cost");
    desk.stage().press(keys::kEnter);
    CHECK(desk.sees("Changed 4 places in 2 files"));
    CHECK(desk.applied.size() == 2);
}

TEST_CASE("the arguments of a call are shown while they are typed" * kSkip) {
    test::HelpDesk desk("def price(count, tax):\n    pass\n\n\n");
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.view().select({{3, 0}, {3, 0}});
    desk.stage().type("price(");
    REQUIRE(desk.sees("price(count: int, tax: int)"));
    CHECK(desk.stage().shows("What it costs."));
    desk.stage().type("1, ");
    CHECK(desk.until([&] { return desk.view().card_shown("arguments"); }));
    desk.stage().press(keys::kEscape);
    CHECK_FALSE(desk.view().card_shown("arguments"));
    desk.stage().type("2, 3");
    desk.stage().wait(1);
    CHECK_FALSE(desk.view().card_shown("arguments")); // closed for this call
    desk.view().select({{2, 0}, {2, 0}});
    desk.stage().type("price(");
    CHECK(desk.sees("price(count: int, tax: int)"));
    desk.view().select({{0, 0}, {0, 0}});
    CHECK(desk.until([&] { return !desk.view().card_shown("arguments"); }));
}

TEST_CASE("a suggestion that brings a call shows its arguments, and Tab the next one" * kSkip) {
    test::HelpDesk desk("def price(count, tax):\n    pass\n\n\n");
    if (!desk.stage().works()) return;
    REQUIRE(desk.ready());
    desk.view().select({{3, 0}, {3, 0}});
    desk.view().insert_snippet({{3, 0}, {3, 0}}, "price(${1:count}, ${2:tax})");
    REQUIRE(desk.view().selected_text() == "count");
    REQUIRE(desk.sees("price(count: int, tax: int)"));
    CHECK(desk.stage().shows("What it costs."));
    desk.view().focus();
    desk.stage().press(keys::kTab);
    REQUIRE(desk.view().selected_text() == "tax");
    CHECK(desk.sees("A part of the price."));
    desk.help().close(); // as the window does when the keyboard goes somewhere else
    CHECK_FALSE(desk.view().card_shown("arguments"));
}

TEST_CASE("formatting changes what the server says, and saving never waits in vain" * kSkip) {
    test::HelpDesk desk("a = 1   \nb = 2\t\n");
    if (!desk.stage().works()) return;
    int done = 0;
    desk.help().format(4, false, [&] { ++done; }); // it is not ready yet
    CHECK(done == 1);
    REQUIRE(desk.ready());
    desk.help().format(4, false, [&] { ++done; });
    REQUIRE(desk.until([&] { return done == 2; }));
    CHECK(desk.document.text().str() == "a = 1\nb = 2\n");
    desk.document.undo();
    CHECK(desk.document.text().str() == "a = 1   \nb = 2\t\n"); // one step
    desk.run("help.format");
    REQUIRE(desk.until([&] { return desk.document.text().str() == "a = 1\nb = 2\n"; }));
    desk.run("help.format");
    CHECK(desk.sees("Nothing to format"));
}

TEST_CASE("without a server every command says what is missing" * kSkip) {
    test::HelpDesk desk(kShop, "");
    if (!desk.stage().works()) return;
    REQUIRE(desk.until([&] { return desk.servers().info(desk.language).state == State::missing; }));
    for (const char* id : {"help.definition", "help.uses", "help.rename", "help.format", "help.explain"}) {
        CAPTURE(id);
        desk.run(id);
        CHECK(desk.stage().shows("Smart help for Python is not here yet"));
        CHECK(desk.stage().shows("It comes with nothing."));
        desk.stage().press(keys::kEscape);
        CHECK_FALSE(desk.stage().shows("Smart help for Python is not here yet"));
    }
}

TEST_CASE("pictures of the cards of help" * doctest::skip()) {
    for (const auto shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        const std::string name = shade == look::Shade::dark ? "dark" : "light";
        test::HelpDesk desk("import math\n\n\ndef price(count, tax):\n    return count * tax\n\n\nprice(2, 3)\nwrong\ntotal = price(3, 4)\n\n");
        REQUIRE(desk.stage().works());
        REQUIRE(desk.ready());
        REQUIRE(desk.until([&] { return !desk.view().marks().empty(); }));
        desk.help().on_rest({8, 0});
        REQUIRE(desk.sees("What wrong is for."));
        desk.stage().save("pictures/help-problem-" + name + ".png");
        desk.stage().press(keys::kEscape);
        desk.view().select({{10, 0}, {10, 0}});
        desk.stage().type("price(1, ");
        REQUIRE(desk.sees("What it costs."));
        desk.stage().wait(1);
        desk.stage().save("pictures/help-arguments-" + name + ".png");
    }
    look::choose(look::Shade::dark, look::Accent::green);
}
