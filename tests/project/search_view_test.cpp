// Finding text in all files, used like a person uses it.
#include "keys/keys.hpp"
#include "project/search_desk.hpp"

#include <bamboo/components/text/TextApi.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>

using namespace guoi;
using Desk = test::SearchDesk;

namespace {

float width_of(std::string_view words) {
    return bamboo::txt::api::measure(words, look::kTextSize, 0, look::kTextFont, bamboo::FontWeight::Regular, false).width;
}

// The rows on the screen that hold these words, and how many of them end too
// early to read them. A row that goes on after them ends in dots.
struct Rows {
    int all = 0;
    int cut = 0;
};
Rows rows_with(const Desk& desk, const std::string& words) {
    Rows out;
    std::istringstream screen(desk.stage->words());
    for (std::string row; std::getline(screen, row);) {
        const std::size_t at = row.find(words);
        if (at == std::string::npos) continue;
        const std::size_t end = at + words.size();
        const float needed = width_of(row.substr(0, end)) + std::min(width_of(row.substr(end)), width_of("\u2026"));
        const bool readable = needed <= desk.stage->place_of(row).w + 0.1f;
        if (!readable) MESSAGE("cut: ", row);
        out.all += 1;
        out.cut += readable ? 0 : 1;
    }
    return out;
}

} // namespace

TEST_CASE("typing finds the words in all files, each match under its file") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.search->start("");
    desk.stage->draw();
    desk.stage->type("price");
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("5 matches in 3 files"));
    CHECK(desk.stage->shows("orders.py"));
    CHECK(desk.stage->shows("price = basket.price"));
    CHECK(desk.stage->shows("return price * 1.2"));
    CHECK(desk.stage->shows("PRICE = 3"));
    CHECK(desk.stage->shows("let price = 0;"));
    desk.stage->type("less");
    desk.stage->wait(0.5f);
    CHECK(desk.sees("Nothing found"));
    CHECK_FALSE(desk.stage->shows("Not searched")); // nothing is left out here
    CHECK_FALSE(desk.stage->shows("orders.py"));
}

TEST_CASE("the words can be read in every row, however wide the letters before them are") {
    Desk desk;
    desk.bakery.write("mill.sql", "SELECT name, SUM(PRICE * QUANTITY) AS total\n"
                                  "WHERE MILL = 'WWWWWWWW' AND WEEK = 'MMXXVI' AND total > MINIMUM\n"
                                  "illi, lilt, jilt, fill, till, (i, l, t, j), [i, l], total = lilt(i, l)\n"
                                  "été, été, été, été, été, été, été, été, été, total, été, été, été\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("total");
    REQUIRE(desk.sees("5 matches in 2 files"));
    for (const float width : {300.0f, 240.0f, 200.0f}) {
        desk.width = width;
        desk.stage->draw();
        const Rows rows = rows_with(desk, "total");
        CHECK(rows.all >= 5);
        CHECK(rows.cut == 0);
    }
    // What the match becomes stands behind it, and the row that is chosen has a button.
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("amount");
    for (int row = 1; row <= 6; ++row) {
        desk.stage->press(keys::kDown);
        const Rows rows = rows_with(desk, "totalamount");
        CHECK(rows.all == 5);
        CHECK(rows.cut == 0);
    }
}

TEST_CASE("one click opens the place, a click on the file closes its matches") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("return price * 1.2"));
    REQUIRE(desk.stage->click("return price * 1.2"));
    CHECK(desk.noted("open shop/orders.py 3:11-16"));
    REQUIRE(desk.stage->click("orders.py"));
    CHECK_FALSE(desk.stage->shows("return price * 1.2"));
    CHECK(desk.stage->shows("PRICE = 3"));
    REQUIRE(desk.stage->click("orders.py"));
    CHECK(desk.stage->shows("return price * 1.2"));
}

TEST_CASE("arrows and Enter are enough") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    const std::string field = desk.stage->keyboard();
    desk.stage->press(keys::kDown); // from the field to the first match
    CHECK(desk.stage->keyboard() != field);
    desk.stage->press(keys::kEnter);
    CHECK(desk.noted("open shop/orders.py 2:4-9"));
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter);
    CHECK(desk.noted("open shop/orders.py 2:19-24"));
    desk.stage->press(keys::kEnd);
    desk.stage->press(keys::kEnter);
    CHECK(desk.noted("open web/cart.ts 2:4-9"));
    desk.stage->press(keys::kLeft);
    desk.stage->press(keys::kLeft);
    CHECK_FALSE(desk.stage->shows("let price = 0;"));
    desk.stage->press(keys::kRight);
    CHECK(desk.stage->shows("let price = 0;"));
    desk.stage->press(keys::kHome);
    desk.stage->press(keys::kUp); // above the first row is the field
    CHECK(desk.stage->keyboard() == field);
}

TEST_CASE("the three switches change at once what is found") {
    Desk desk;
    desk.bakery.write("web/list.ts", "let prices = [];\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("6 matches in 4 files"));
    desk.stage->press('C', keys::kAlt);
    desk.stage->wait(0.5f);
    CHECK(desk.sees("5 matches in 3 files")); // no PRICE
    desk.stage->press('W', keys::kAlt);
    desk.stage->wait(0.5f);
    CHECK(desk.sees("4 matches in 2 files")); // no prices
    desk.stage->press('R', keys::kAlt);
    desk.look_for("p.ice|cart");
    CHECK(desk.sees("5 matches in 2 files"));
}

TEST_CASE("a pattern that is not finished says so, and goes on when it is") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.search->start("");
    desk.stage->draw();
    desk.stage->type("(price");
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("Nothing found"));
    desk.stage->press('R', keys::kAlt);
    desk.stage->wait(0.5f);
    CHECK(desk.sees("This pattern does not work: missing closing parenthesis"));
    desk.stage->type(")");
    desk.stage->wait(0.5f);
    CHECK(desk.sees("5 matches in 3 files"));
}

TEST_CASE("nothing found: what the search left out is named, three at most") {
    Desk desk;
    SUBCASE("what Git ignores") {
        desk.bakery.write(".gitignore", "*.log\n");
        desk.bakery.write("oven.log", "300 degrees\n");
        desk.open();
        if (!desk.stage->works()) return;
        desk.look_for("degrees");
        CHECK(desk.sees("Nothing found. Not searched: oven.log"));
    }
    SUBCASE("the usual heavy folders, without Git") {
        for (const char* folder : {"build", "dist", "node_modules", "target"}) desk.bakery.write(std::string(folder) + "/oven.txt", "300 degrees\n");
        desk.open();
        if (!desk.stage->works()) return;
        desk.look_for("degrees");
        CHECK(desk.sees("Nothing found. Not searched: build, dist, node_modules and more"));
    }
}

TEST_CASE("the second field keeps the search to some files") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    REQUIRE(desk.stage->click("Files, such as *.py or shop/"));
    desk.stage->type("*.ts");
    desk.stage->wait(0.5f);
    CHECK(desk.sees("1 match in 1 file"));
    CHECK(desk.stage->shows("cart.ts"));
}

TEST_CASE("the results follow files that change on disk") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.bakery.write("shop/orders.py", "price = 1\n");
    CHECK(desk.sees("3 matches in 3 files"));
    std::filesystem::remove(desk.bakery.full("shop/prices.py"));
    CHECK(desk.sees("2 matches in 2 files"));
    std::filesystem::rename(desk.bakery.full("web"), desk.bakery.full("old"));
    CHECK(desk.loses("web"));
    CHECK(desk.stage->shows("2 matches in 2 files"));
}

TEST_CASE("a file that gets its first match comes into the list, and so does one in a new folder") {
    Desk desk;
    desk.bakery.write("readme.md", "Bread and cakes\n");
    desk.bakery.write(".gitignore", "*.log\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("oven");
    REQUIRE(desk.sees("Nothing found"));
    desk.bakery.write("build.log", "oven\n"); // hidden, so it stays out
    desk.bakery.write("readme.md", "Bread and cakes from our oven\n");
    CHECK(desk.sees("1 match in 1 file"));
    desk.bakery.write("kitchen/tools/list.txt", "the oven\n");
    CHECK(desk.sees("2 matches in 2 files"));
    desk.bakery.write(".gitignore", "kitchen/\n"); // hides one, and shows another
    CHECK(desk.loses("list.txt"));
    CHECK(desk.sees("build.log"));
    CHECK(desk.stage->shows("2 matches in 2 files"));
}

TEST_CASE("the results follow what somebody types in an open file, and takes back") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.open_files[desk.bakery.full("shop/orders.py")] = {text::Text(desk.bakery.text("shop/orders.py")), false};
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.type_in("shop/orders.py", "price\n# two\n" + desk.bakery.text("shop/orders.py"));
    REQUIRE(desk.sees("6 matches in 3 files"));
    REQUIRE(desk.stage->click("return price * 1.2"));
    CHECK(desk.noted("open shop/orders.py 5:11-16")); // where it is now
    desk.take_back("shop/orders.py");
    CHECK(desk.sees("5 matches in 3 files"));
    desk.type_in("shop/orders.py", "nothing\n");
    CHECK(desk.sees("2 matches in 2 files"));
    desk.take_back("shop/orders.py");
    CHECK(desk.sees("5 matches in 3 files"));
}

TEST_CASE("a file gets into the list with the first match that is typed in it") {
    Desk desk;
    desk.bakery.write(".gitignore", "*.log\n");
    desk.bakery.write("build.log", "\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("oven");
    REQUIRE(desk.sees("Nothing found"));
    desk.type_in("build.log", "oven\n"); // hidden, so it stays out
    desk.type_in("shop/prices.py", "ove");
    desk.type_in("shop/prices.py", "oven");
    CHECK(desk.sees("1 match in 1 file"));
    CHECK(desk.stage->shows("prices.py"));
}

TEST_CASE("words that are chosen in the code are searched at once") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("basket\nand more");
    CHECK(desk.sees("2 matches in 1 file"));
    desk.stage->type("cart"); // the words were all chosen, so typing takes their place
    desk.stage->wait(0.5f);
    CHECK(desk.sees("1 match in 1 file"));
    desk.search->start(""); // nothing chosen in the code: the last words stay
    desk.stage->draw();
    CHECK(desk.stage->shows("cart"));
}

TEST_CASE("more matches than anybody can read are cut off with a word about it") {
    Desk desk;
    std::string text;
    for (int i = 0; i < 51'000; ++i) text += "crumb\n";
    desk.bakery.write("crumbs.txt", text);
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("crumb");
    CHECK(desk.sees("There are more than 50,000 matches. Type more letters to see fewer."));
    CHECK(desk.stage->shows("50,000 matches in 1 file"));
    // With room for more it is made anew.
    desk.bakery.write("crumbs.txt", "crumb\n");
    CHECK(desk.sees("1 match in 1 file"));
    CHECK(desk.loses("There are more than 50,000 matches"));
}

TEST_CASE("after Stop a change does not begin the search again, but the list stays true") {
    Desk desk;
    desk.bakery.write("a.txt", "flour1\n");
    desk.bakery.write("slow.txt", std::string(200'000, 'x') + "\n"); // seconds for this pattern
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("(?:[a-z][a-z])+[0-9]");
    desk.stage->press('R', keys::kAlt);
    // Not with sees(), which would wait until the slow file is given up.
    for (int i = 0; i < 300 && !(desk.stage->shows("Stop") && desk.stage->shows("1 match in 1 file")); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        platform::run_window_tasks();
        desk.stage->wait(0.1f);
        desk.stage->draw();
    }
    REQUIRE(desk.stage->shows("1 match in 1 file")); // the slow file does not hold it back
    REQUIRE(desk.stage->click("Stop"));
    REQUIRE(desk.sees("You stopped the search, so there may be more."));
    desk.bakery.write("b.txt", "four4\n");
    desk.bakery.write(".gitignore", "*.log\n");
    desk.bakery.write("a.txt", "flour1\nfour4\n");
    CHECK(desk.sees("2 matches in 1 file"));
    desk.stage->wait(0.5f);
    CHECK(desk.stage->shows("You stopped the search"));
    CHECK_FALSE(desk.stage->shows("b.txt"));
}

TEST_CASE("nothing is drawn again while nothing happens") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    platform::settle();
    desk.stage->draw();
    const int before = desk.stage->builds();
    desk.stage->wait(3);
    CHECK(desk.stage->builds() - before <= 2);
}

// Run with --no-skip. Each step has to fit into one picture of the screen, 16 ms.
TEST_CASE("speed of a list with 50,000 matches" * doctest::skip()) {
    Desk desk;
    std::string lines;
    for (int i = 0; i < 100; ++i) lines += "    price = basket.price_of(item) * amount\n";
    for (int i = 0; i < 300; ++i) desk.bakery.write("part-" + std::to_string(i / 20) + "/file-" + std::to_string(i) + ".py", lines);
    desk.open();
    if (!desk.stage->works()) return;
    const auto time = [](const std::string& what, const auto& act) {
        constexpr int kTimes = 20;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < kTimes; ++i) act();
        const std::chrono::duration<double, std::milli> all = std::chrono::steady_clock::now() - start;
        MESSAGE(what << ": " << all.count() / kTimes << " ms");
    };
    desk.look_for("price");
    REQUIRE(desk.sees("50,000"));
    time("one drawing", [&] { desk.stage->draw(); });
    desk.stage->press(keys::kDown);
    time("one row down", [&] { desk.stage->press(keys::kDown); });
    time("to the end and back", [&] { desk.stage->press(keys::kEnd), desk.stage->press(keys::kHome); });
    time("close a file and open it", [&] { desk.stage->press(keys::kLeft), desk.stage->press(keys::kRight); });
    int letters = 0;
    time("a letter typed in an open file", [&] { desk.type_in("part-0/file-0.py", std::string(static_cast<std::size_t>(++letters), 'x') + "\n" + lines); });
}

// Look at them after changing how the search looks; run with --no-skip.
TEST_CASE("pictures of the search" * doctest::skip()) {
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        const std::string place = std::string("/tmp/guoi-search-") + (shade == look::Shade::dark ? "dark-" : "light-");
        Desk desk;
        desk.width = 250;
        desk.bakery.write("web/src/components/basket/basket-with-a-long-name.component.ts", "export function price(basket: Basket, rounding = true) { return basket.price; }\n");
        desk.open();
        if (!desk.stage->works()) return;
        desk.stage->draw();
        CHECK(desk.stage->save(place + "0-empty.png"));
        desk.look_for("price");
        REQUIRE(desk.sees("7 matches in 4 files"));
        CHECK(desk.stage->save(place + "1-found.png"));
        desk.stage->press(keys::kDown);
        desk.stage->press(keys::kDown);
        CHECK(desk.stage->save(place + "2-keyboard.png"));
        desk.stage->press('H', keys::kCtrl | keys::kShift);
        desk.stage->type("cost");
        desk.stage->hover("prices.py");
        CHECK(desk.stage->save(place + "3-replace.png"));
        desk.stage->click("Replace all");
        CHECK(desk.stage->save(place + "4-question.png"));
        desk.stage->press(keys::kEscape);
        desk.look_for("nowhere");
        REQUIRE(desk.sees("Nothing found"));
        CHECK(desk.stage->save(place + "5-nothing.png"));
        desk.look_for("(nowhere");
        desk.stage->press('R', keys::kAlt);
        desk.stage->wait(0.5f);
        REQUIRE(desk.sees("This pattern does not work"));
        CHECK(desk.stage->save(place + "6-pattern.png"));
        desk.stage->press('R', keys::kAlt);
        desk.look_for("price");
        REQUIRE(desk.sees("7 matches in 4 files"));
        desk.stage->click("Replace all");
        desk.stage->click("Replace");
        REQUIRE(desk.sees("Nothing left to replace"));
        CHECK(desk.stage->save(place + "7-replaced.png"));
    }
    look::choose(look::Shade::dark, look::Accent::green);
}
