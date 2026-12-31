// Replacing in all files, used like a person uses it.
#include "keys/keys.hpp"
#include "project/search_desk.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <memory>
#include <string>
#include <thread>

using namespace guoi;
using Desk = test::SearchDesk;

namespace {

// Other rules may change anything, so the view searches the same again. It finds
// nothing as long as the slow disk is there.
std::unique_ptr<test::SlowDisk> while_it_searches_again(const Desk& desk, const std::string& rules) {
    desk.index->touched({desk.bakery.write(".gitignore", rules)});
    platform::settle(); // the view knows it now, and begins with the next drawing
    auto slow = std::make_unique<test::SlowDisk>();
    desk.stage->draw();
    std::this_thread::sleep_for(std::chrono::milliseconds(320)); // before that it does not say so
    desk.stage->draw();
    REQUIRE(desk.stage->shows("Stop"));
    return slow;
}

} // namespace

TEST_CASE("every result shows what it will become, and one of them can be replaced") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    CHECK(desk.stage->shows("return pricecost * 1.2")); // the old word struck through, the new one behind it
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("4 matches in 3 files"));
    CHECK(desk.bakery.text("shop/orders.py") == "def total(basket):\n    cost = basket.price\n    return price * 1.2\n");
    // The next one is chosen, so the same keys go on.
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("3 matches in 3 files"));
    CHECK(desk.bakery.text("shop/orders.py") == "def total(basket):\n    cost = basket.cost\n    return price * 1.2\n");
}

TEST_CASE("a match that becomes a very long text shows only the start of it") {
    Desk desk;
    desk.bakery.write("web/all.js", "start" + std::string(20'000, 'x') + "\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("start(.+)");
    desk.stage->press('R', keys::kAlt);
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("1 match in 1 file"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("new$1");
    CHECK(desk.stage->shows("newxxx"));
    CHECK(desk.stage->words().size() < 2'000); // to lay out all of it would hold the window up
}

TEST_CASE("the command to replace in all files asks for what is still missing") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    // Nothing is known yet: the words to look for come first.
    desk.search->start_replacing("");
    desk.stage->draw();
    desk.stage->type("cart");
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("1 match in 1 file"));
    // Back in the code a word is chosen: only the new one is missing.
    desk.stage->click(600, 300);
    REQUIRE(desk.stage->keyboard().empty());
    desk.search->start_replacing("price");
    desk.stage->draw();
    desk.stage->type("cost");
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("5 matches in 3 files"));
    CHECK(desk.stage->shows("return pricecost * 1.2"));
}

TEST_CASE("Tab goes from the old words to the new ones, and Shift Tab back") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.search->start_replacing("");
    desk.stage->draw();
    desk.stage->type("cart");
    desk.stage->press(keys::kTab);
    desk.stage->type("basket");
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("1 match in 1 file"));
    CHECK(desk.stage->shows("const cartbasket = [];"));
    desk.stage->press(keys::kTab, keys::kShift);
    desk.stage->type("price"); // takes the place of the old words
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("5 matches in 3 files"));
    CHECK(desk.stage->shows("return pricebasket * 1.2"));
    // The new words are there already, and chosen as well.
    desk.stage->press(keys::kTab);
    desk.stage->type("cost");
    CHECK(desk.stage->shows("return pricecost * 1.2"));
}

TEST_CASE("the command to replace leaves the words alone while somebody types in the search") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.search->start_replacing("total"); // that is what is chosen in the code
    REQUIRE(desk.sees("Replace all"));
    CHECK(desk.stage->shows("5 matches in 3 files"));
    desk.search->start_replacing("total");
    REQUIRE(desk.loses("Replace all"));
    CHECK(desk.stage->shows("5 matches in 3 files"));
}

TEST_CASE("the button on a row replaces it, and on a file all that is in it") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    REQUIRE(desk.stage->hover("orders.py")); // brings the button up at the right end
    const bamboo::Rect row = desk.stage->place_of("orders.py");
    desk.stage->click(300 - 8 - 24, row.y + row.h / 2);
    REQUIRE(desk.sees("2 matches in 2 files"));
    CHECK(desk.sees("Replaced 3 matches in orders.py"));
    CHECK(desk.bakery.text("shop/orders.py") == "def total(basket):\n    cost = basket.cost\n    return cost * 1.2\n");
}

TEST_CASE("the numbers stay whole in a narrow side bar, and the button goes below them") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    const bamboo::Rect wide = desk.stage->place_of("5 matches in 3 files");
    CHECK(desk.stage->place_of("Replace all").y < wide.y + wide.h);
    desk.width = 172; // the least that the window allows
    desk.stage->draw();
    const bamboo::Rect narrow = desk.stage->place_of("5 matches in 3 files");
    CHECK(narrow.w == doctest::Approx(wide.w));
    CHECK(desk.stage->place_of("Replace all").y > narrow.y + narrow.h);
}

TEST_CASE("replacing everything asks once with the numbers") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    const std::string cart = desk.bakery.full("web/cart.ts");
    desk.open_files[cart] = {text::Text(desk.bakery.text("web/cart.ts")), false};
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    REQUIRE(desk.stage->click("Replace all"));
    REQUIRE(desk.sees("Replace 5 matches in 3 files?"));
    CHECK(desk.bakery.text("shop/prices.py") == "PRICE = 3\n");
    REQUIRE(desk.stage->click("Replace"));
    CHECK(desk.sees("Replaced 5 matches in 3 files"));
    CHECK(desk.loses("orders.py"));
    CHECK(desk.bakery.text("shop/prices.py") == "cost = 3\n");
    // What is open changes in the window, where it can be undone.
    CHECK(desk.noted("edited web/cart.ts"));
    CHECK(desk.open_files[cart].text.str() == "const cart = [];\nlet cost = 0;");
    CHECK(desk.bakery.text("web/cart.ts") == "const cart = [];\nlet price = 0;");
}

TEST_CASE("text that was typed but not saved is searched and replaced as it is on screen") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    const std::string cart = desk.bakery.full("web/cart.ts");
    desk.open_files[cart] = {text::Text("// price, price\nlet cart;"), true};
    desk.look_for("price");
    REQUIRE(desk.sees("6 matches in 3 files"));
    CHECK(desk.stage->shows("// price, price"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("Replace 6 matches in 3 files?"));
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("Replaced 6 matches in 3 files"));
    CHECK(desk.open_files[cart].text.str() == "// cost, cost\nlet cart;");
    CHECK(desk.bakery.text("web/cart.ts") == "const cart = [];\nlet price = 0;");
}

TEST_CASE("saving a file does not bring back what was replaced in it") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    const std::string prices = desk.bakery.full("shop/prices.py");
    desk.open_files[prices] = {text::Text(desk.bakery.text("shop/prices.py")), false};
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("price_of_all"); // the old word is in the new one
    REQUIRE(desk.stage->click("Replace all"));
    REQUIRE(desk.stage->click("Replace"));
    REQUIRE(desk.sees("Nothing left to replace"));
    desk.open_files[prices].unsaved = false;
    desk.bakery.write("shop/prices.py", desk.open_files[prices].text.str());
    desk.bakery.write("last.txt", "one more price\n"); // this one is really new
    REQUIRE(desk.sees("last.txt"));
    CHECK(desk.stage->shows("1 match in 1 file"));
    // Asked once more, the new words count like all others.
    desk.look_for("price_");
    CHECK(desk.sees("5 matches in 3 files"));
}

TEST_CASE("what is replaced and then taken back is in the list again") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    const std::string orders = desk.bakery.full("shop/orders.py");
    desk.open_files[orders] = {text::Text(desk.bakery.text("shop/orders.py")), false};
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("price_of_all"); // the old word is in the new one
    REQUIRE(desk.stage->click("Replace all"));
    REQUIRE(desk.stage->click("Replace"));
    REQUIRE(desk.sees("Nothing left to replace"));
    desk.take_back("shop/orders.py");
    CHECK(desk.sees("3 matches in 1 file"));
    desk.take_back("shop/orders.py"); // and done again
    CHECK(desk.sees("Nothing left to replace"));
}

TEST_CASE("a file that changed meanwhile is left alone and named") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("Replace 5 matches in 3 files?"));
    desk.bakery.write("shop/prices.py", "# now\nPRICE = 3\n");
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("Replaced 4 matches in 2 files. prices.py was left alone: It changed after the search"));
    CHECK(desk.stage->shows("1 file was left alone"));
    CHECK(desk.bakery.text("shop/prices.py") == "# now\nPRICE = 3\n");
    CHECK(desk.sees("1 match in 1 file"));
    // Another change brings a new list, and does not wipe out the bad news.
    desk.bakery.write("last.txt", "one more price\n");
    CHECK(desk.sees("2 matches in 2 files"));
    CHECK(desk.stage->shows("1 file was left alone"));
}

TEST_CASE("a letter typed while the replacing is worked out does not move it to other words") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    const std::string prices = desk.bakery.full("shop/prices.py");
    desk.open_files[prices] = {text::Text(desk.bakery.text("shop/prices.py")), false};
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("Replace 5 matches in 3 files?"));
    {
        const test::SlowDisk slow;
        desk.stage->press(keys::kEnter);
        desk.type_in("shop/prices.py", "# PRICE = 3\n");
    }
    CHECK(desk.sees("Replaced 4 matches in 2 files. prices.py was left alone: It changed after the search"));
    CHECK(desk.open_files[prices].text.str() == "# PRICE = 3\n");
    CHECK(desk.bakery.text("shop/prices.py") == "PRICE = 3\n");
}

TEST_CASE("the list can be used while the same is searched again because files changed") {
    Desk desk;
    desk.bakery.write(".gitignore", "*.log\n");
    desk.bakery.write("web/oven.log", "price\n"); // hidden until there are other rules
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    {
        const auto slow = while_it_searches_again(desk, "");
        desk.stage->press(keys::kEnter); // to the first match
        desk.stage->press(keys::kEnter, keys::kCtrl);
    }
    // One match less, and the one that only this search could find.
    CHECK(desk.sees("5 matches in 4 files"));
    CHECK(desk.stage->shows("oven.log"));
    CHECK(desk.bakery.text("shop/orders.py").starts_with("def total(basket):\n    cost = basket.price\n"));
    desk.stage->press(keys::kEscape);
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("Replace 5 matches in 4 files?"));
    {
        const auto slow = while_it_searches_again(desk, "*.tmp\n");
        desk.stage->press(keys::kEnter);
    }
    CHECK(desk.sees("Replaced 5 matches in 4 files"));
    CHECK(desk.bakery.text("web/oven.log") == "cost\n");
}

TEST_CASE("whoever closes the folder in the middle of Replace all waits until every file is done") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    std::string closed;
    desk.search->when_replaced([&] { closed += "at once, "; });
    CHECK(closed == "at once, ");
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("Replace 5 matches in 3 files?"));
    {
        const test::SlowDisk slow;
        desk.stage->press(keys::kEnter);
        desk.search->when_replaced([&] { closed += desk.bakery.text("web/cart.ts"); });
        desk.stage->draw();
        CHECK(closed == "at once, ");
    }
    CHECK(test::soon([&] { return closed == "at once, const cart = [];\nlet cost = 0;"; }));
    CHECK(desk.bakery.text("shop/prices.py") == "cost = 3\n");
}

TEST_CASE("whoever closes the folder a second time does not wait for a disk that hangs") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.sees("Replace 5 matches in 3 files?"));
    std::string closed;
    {
        const test::SlowDisk slow;
        desk.stage->press(keys::kEnter);
        desk.search->when_replaced([&] { closed += "first"; });
        desk.search->when_replaced([&] { closed += "second"; });
        CHECK(closed == "second");
    }
    CHECK(desk.sees("Replaced 5 matches in 3 files"));
    CHECK(closed == "second");
}

TEST_CASE("the keyboard goes back to the field when the last result is replaced") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("PRICE = 3");
    REQUIRE(desk.sees("1 match in 1 file"));
    const std::string field = desk.stage->keyboard();
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("x");
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter, keys::kCtrl);
    CHECK(desk.loses("prices.py"));
    CHECK(desk.stage->keyboard() == field);
    CHECK(desk.bakery.text("shop/prices.py") == "x\n");
}
