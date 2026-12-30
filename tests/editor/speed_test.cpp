// How long the window has to wait for the code area with big files. Skipped by
// default: a busy computer would make these fail. To see the numbers:
//   guoi_editor_tests -tc="*nobody waits*" --no-skip
#include "editor/find_commands.hpp"
#include "editor/hands.hpp"
#include "editor/pane.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>

using guoi::test::Hands;
using guoi::text::Position;

namespace {

using Clock = std::chrono::steady_clock;

// A picture every 8 milliseconds is what fast screens show.
constexpr double kOnePicture = 8;

double milliseconds(const std::function<void()>& work) {
    const Clock::time_point start = Clock::now();
    work();
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

void once(const char* what, const std::function<void()>& work) { std::printf("%-48s %8.2f ms\n", what, milliseconds(work)); }

// The longest and the usual time of many turns.
void several(const char* what, int times, const std::function<void(int)>& work) {
    std::vector<double> took;
    for (int i = 0; i < times; ++i) took.push_back(milliseconds([&] { work(i); }));
    std::sort(took.begin(), took.end());
    const double usual = took[took.size() / 2];
    const double most = took[took.size() * 98 / 100];
    std::printf("%-48s %8.2f ms usually, 98 of 100 below %7.2f, longest %7.2f\n", what, usual, most, took.back());
    CHECK_MESSAGE(most < kOnePicture, what);
}

// What the window does while helper threads work: it takes their results. Says
// how long that was in all, and the longest time the window could do nothing else.
void until(const char* what, const std::function<bool()>& done) {
    const Clock::time_point start = Clock::now();
    double longest = 0;
    while (!done()) {
        longest = std::max(longest, milliseconds([] { guoi::platform::run_window_tasks(); }));
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        if (Clock::now() - start > std::chrono::seconds(60)) FAIL("never ends: " << what);
    }
    const double all = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    std::printf("%-48s %8.2f ms on a helper thread, the window waits %7.2f\n", what, all, longest);
    CHECK_MESSAGE(longest < kOnePicture, what);
}

// 10 MB, which is about 177,000 lines.
std::string big_code() {
    std::string out;
    for (int i = 0; out.size() < 10'000'000; ++i) {
        out += "def price_of_order_" + std::to_string(i) + "(order, customer, discount=0.1):\n";
        out += "    # The price of everything in this order, with the discount of the customer taken off\n";
        out += "    lines = [item.price * item.quantity for item in order.items if item.quantity > 0]\n";
        out += "    total = sum(lines) * (1 - discount) if customer.is_regular else sum(lines)\n";
        out += "    return round(total, 2)\n\n";
    }
    return out;
}

// Code that was made small for the web: a megabyte in one line.
std::string long_line() {
    std::string out;
    for (int i = 0; out.size() < 1'000'000; ++i) out += "function f" + std::to_string(i) + "(a,b){return a.price*b.count+\"é\".length} ";
    return out;
}

void type_everywhere(Hands& hands, Position middle) {
    const Position end = hands.document.text().position(hands.document.text().size());
    hands.view.select({{0, 0}, {0, 0}});
    several("a key at the start", 200, [&](int) { hands.type("x"); });
    hands.view.select({middle, middle});
    several("a key in the middle", 200, [&](int) { hands.type("x"); });
    several("a word selected, then the next one", 40, [&](int) { hands.press(guoi::keys::kLeft, guoi::keys::kCtrl | guoi::keys::kShift); });
    hands.view.select({end, end});
    several("a key at the end", 200, [&](int) { hands.type("x"); });
    several("undo", 20, [&](int) { hands.run("undo"); });
    several("everything selected", 10, [&](int) { hands.run("select_all"); });
}

} // namespace

TEST_CASE("a big file: nobody waits for a key or for scrolling" * doctest::skip()) {
    const std::string text = big_code();
    std::printf("\n%.1f MB, %ld lines\n", static_cast<double>(text.size()) / 1e6, static_cast<long>(std::count(text.begin(), text.end(), '\n')));
    std::unique_ptr<Hands> hands;
    guoi::text::Text read;
    once("open: read the bytes (on a helper thread)", [&] { read = guoi::text::Text(text); });
    several("open: document, view, first drawing", 1, [&](int) { hands = std::make_unique<Hands>(read, guoi::syntax::plain_text(), guoi::editor::Options{}); });
    type_everywhere(*hands, {50000, 0});
    several("Enter in the middle", 100, [&](int i) {
        if (i == 0) hands->view.select({{50000, 0}, {50000, 0}});
        hands->press(guoi::keys::kEnter);
    });
    several("scrolling", 300, [&](int i) {
        hands->view.scroll_to_line(i * 300);
        hands->build();
    });
    guoi::editor::Options wrapped;
    wrapped.wrap = true;
    once("long lines go on below", [&] {
        hands->view.set_options(wrapped);
        hands->build();
    });
    several("a key with long lines going on below", 200, [&](int) { hands->type("x"); });
}

TEST_CASE("a big file with colours: nobody waits" * doctest::skip()) {
    std::unique_ptr<Hands> hands;
    const guoi::text::Text text(big_code());
    std::printf("\n%.1f MB of Python with its colours\n", static_cast<double>(text.size()) / 1e6);
    several("open: document, view, first drawing", 1, [&](int) { hands = std::make_unique<Hands>(text, guoi::syntax::language_for("big.py"), guoi::editor::Options{}); });
    until("the first colours", [&] { return !hands->syntax.line(0).empty(); });
    guoi::platform::settle();
    type_everywhere(*hands, {50000, 0});
    guoi::platform::settle();
    hands->view.select({{50000, 0}, {50000, 0}});
    double longest = 0;
    several("a key, and what the helper thread sends back", 100, [&](int) {
        hands->type("x");
        longest = std::max(longest, milliseconds([] { guoi::platform::run_window_tasks(); }));
        hands->build();
    });
    std::printf("%-48s %8.2f ms\n", "  of this, taking new colours, at most", longest);
    guoi::platform::settle();
    std::printf("%-48s %8zu functions, %zu parts to fold\n", "", hands->syntax.symbols().size(), hands->syntax.folds().size());
    const auto scroll = [&](int i) {
        hands->view.scroll_to_line(i * 300);
        hands->build();
        guoi::platform::run_window_tasks();
    };
    several("scrolling", 300, scroll);
    several("fold everything", 1, [&](int) { hands->run("fold_all"); });
    several("scrolling with everything folded", 300, scroll);
    several("a key with everything folded", 50, [&](int) { hands->type("x"); });
    several("unfold everything", 1, [&](int) { hands->run("unfold_all"); });
    hands->view.select({{50000, 0}, {50000, 0}});
    several("fold this part, unfold it", 20, [&](int i) { hands->run(i % 2 == 0 ? "fold" : "unfold"); });
    several("grow the selection", 8, [&](int) { hands->run("grow"); });
    guoi::platform::settle();
}

TEST_CASE("a big file: nobody waits for the find bar" * doctest::skip()) {
    Hands hands(big_code(), "big.py");
    // The bar's own functions, without the field one types in.
    const auto pane = std::make_shared<guoi::editor::Pane>(hands.view, "other", hands.document, hands.syntax);
    pane->ui = &hands.ui;
    std::printf("\nfinding in %.1f MB\n", static_cast<double>(hands.document.text().size()) / 1e6);
    guoi::editor::open_find(*pane, true);
    const auto look = [&](const char* words, bool pattern = false) {
        several(words, 1, [&](int) { guoi::editor::look_for(*pane, {.words = words, .pattern = pattern}); });
        guoi::platform::settle();
        std::printf("%-48s %8zu places\n", "", pane->finding.places().list.size());
    };
    for (const char* words : {"p", "pr", "pri", "price", "e"}) {
        several("a letter in the field", 1, [&](int) { guoi::editor::look_for(*pane, {.words = words}); });
        until(words, [&] { return pane->finding.ready(); });
        std::printf("%-48s %8zu places\n", "", pane->finding.places().list.size());
    }
    several("the next place", 50, [&](int) { guoi::editor::go_to_place(*pane, false); });
    several("a key in the code while there are a million", 50, [&](int) { hands.type("x"); });
    look("[a-z]+_price", true);
    pane->find_bar.with = "cost";
    guoi::editor::look_for(*pane, {.words = "price"});
    guoi::platform::settle();
    const std::size_t places = pane->finding.places().list.size();
    const std::uint64_t version = hands.document.version();
    several("replace all: the press", 1, [&](int) { guoi::editor::replace_all(*pane); });
    until("replace all", [&] { return hands.document.version() != version; });
    std::printf("%-48s %8zu places\n", "", places);
    several("replace all: the next drawing", 1, [&](int) { hands.build(); });
    several("replace all: undo", 1, [&](int) { hands.run("undo"); });
    guoi::platform::settle();
}

TEST_CASE("many cursors and big pieces of text: nobody waits" * doctest::skip()) {
    Hands hands(guoi::text::Text(big_code()), guoi::syntax::plain_text(), {});
    std::printf("\nmany cursors in %.1f MB\n", static_cast<double>(hands.document.text().size()) / 1e6);
    std::vector<guoi::editor::Cursor> cursors;
    for (int i = 0; i < 400; ++i) cursors.push_back({hands.document.text().line_start(i * 400), hands.document.text().line_start(i * 400)});
    hands.document.set_cursors(cursors);
    several("a key at 400 cursors", 50, [&](int) { hands.type("x"); });
    several("an arrow at 400 cursors", 50, [&](int) { hands.press(guoi::keys::kRight); });
    hands.view.select({{4, 11}, {4, 16}}); // "round"
    once("all same words", [&] { hands.run("all_matches"); });
    std::printf("%-48s %8zu cursors\n", "", hands.document.cursors().size());
    once("a key at all of them", [&] { hands.type("x"); });
    once("the next key", [&] { hands.type("x"); });
    once("an arrow at all of them", [&] { hands.press(guoi::keys::kRight); });
    once("undo", [&] { hands.run("undo"); });
    hands.press(guoi::keys::kEscape);
    hands.ui.clipboard = big_code().substr(0, 5'000'000);
    once("paste 5 MB", [&] { hands.run("paste"); });
    several("a key after it", 50, [&](int) { hands.type("x"); });
    once("everything selected and copied", [&] {
        hands.run("select_all");
        hands.run("copy");
    });
    once("everything deleted", [&] { hands.press(guoi::keys::kDelete); });
    once("undo", [&] { hands.run("undo"); });
}

TEST_CASE("a line of a megabyte: nobody waits" * doctest::skip()) {
    const guoi::text::Text text(long_line());
    for (const bool wrap : {false, true}) {
        std::printf("\none line of %.1f MB%s\n", static_cast<double>(text.size()) / 1e6, wrap ? ", going on below" : "");
        guoi::editor::Options options;
        options.wrap = wrap;
        std::unique_ptr<Hands> hands;
        several("open: document, view, first drawing", 1, [&](int) { hands = std::make_unique<Hands>(text, guoi::syntax::plain_text(), options); });
        type_everywhere(*hands, {0, 500000});
        several("the wheel", 100, [&](int) { hands->wheel(wrap ? 0.0f : 3.0f, wrap ? 3.0f : 0.0f); });
        hands->view.select({{0, 500000}, {0, 500000}});
        several("up and down", 50, [&](int i) { hands->press(i % 2 == 0 ? guoi::keys::kDown : guoi::keys::kUp); });
        // One letter is selected, and it is in the line many thousand times.
        hands->press(guoi::keys::kRight, guoi::keys::kShift);
        several("drawing with one letter selected", 20, [&](int) { hands->build(); });
        hands->run("find");
        guoi::platform::settle();
        several("drawing with every such letter marked", 20, [&](int) { hands->build(); });
        several("a key while every such letter is marked", 20, [&](int) { hands->type("x"); });
        guoi::platform::settle();
    }
}

TEST_CASE("a line of a megabyte with colours: nobody waits" * doctest::skip()) {
    std::printf("\none line of a megabyte of JavaScript with its colours\n");
    std::unique_ptr<Hands> hands;
    const guoi::text::Text text(long_line());
    several("open: document, view, first drawing", 1, [&](int) { hands = std::make_unique<Hands>(text, guoi::syntax::language_for("small.js"), guoi::editor::Options{}); });
    guoi::platform::settle();
    std::printf("%-48s %8zu colours in the line\n", "", hands->syntax.line(0).size());
    type_everywhere(*hands, {0, 500000});
    guoi::platform::settle();
}
