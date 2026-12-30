// What somebody reads stays where it is when the letters, the window or the
// rows around it change.
#include "editor/hands.hpp"
#include "editor/screen.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

using guoi::editor::Options;
using guoi::text::Position;
namespace keys = guoi::keys;

namespace {

std::string many_lines(int count) {
    std::string out;
    for (int i = 0; i < count; ++i) out += "line " + std::to_string(i) + "\n";
    return out;
}

// Each of them takes several rows when long lines go on below.
std::string many_paragraphs(int count) {
    std::string words;
    for (int i = 0; i < 80; ++i) words += "word" + std::to_string(i) + ' ';
    std::string out;
    for (int i = 0; i < count; ++i) out += words + "\n";
    return out;
}

// Functions of four lines, each followed by an empty one: number n starts at line 5n.
std::string many_functions(int count) {
    std::string out;
    for (int i = 0; i < count; ++i) out += "def f" + std::to_string(i) + "():\n    a = 1\n    b = 2\n    return a\n\n";
    return out;
}

class Reader : public guoi::test::Hands {
public:
    explicit Reader(const std::string& text, const Options& options = {}) : Hands(text, guoi::syntax::language_for("shop.py"), options) {
        guoi::platform::settle(); // the parts that can be folded
        build();
    }
    void scroll_to(int line) {
        view.scroll_to_line(line);
        build();
    }
    void change(const Options& options) {
        view.set_options(options);
        build();
    }
    void caret_to(Position place) {
        view.select({place, place});
        build();
    }
    [[nodiscard]] int first_line() const { return view.first_line(); }
    [[nodiscard]] bool caret_in(float height) {
        const float y = pixel({view.caret().line, 0}).second;
        return y > 0 && y < height;
    }
    // The place at the left edge of a row of the window. Ctrl and a click only
    // ask for it: the caret stays where it is.
    [[nodiscard]] Position start_of_row(int row, float letters = 13) {
        Position out;
        view.on_follow = [&out](Position place) { out = place; };
        const guoi::editor::Sizes sizes = guoi::editor::sizes_for(letters, document.text().line_count());
        click_pixel(sizes.text + 1, (static_cast<float>(row) + 0.5f) * sizes.row, keys::kCtrl);
        view.on_follow = nullptr;
        return out;
    }
};

} // namespace

TEST_CASE("bigger and smaller letters leave the same line at the top of the window") {
    Reader reader(many_lines(2000));
    reader.scroll_to(1000);
    const float before = reader.scrolled();
    for (const float size : {14.0f, 17.0f, 24.0f, 9.0f}) {
        reader.change({.font_size = size});
        CHECK(reader.first_line() == 1000);
    }
    reader.change({});
    CHECK(reader.scrolled() == before);
}

TEST_CASE("the line with the caret does not move while the letters get bigger and smaller") {
    Reader reader(many_lines(2000));
    reader.scroll_to(1000);
    reader.caret_to({1012, 0});
    const float before = reader.scrolled();
    const float height = 1012 * 21 - before;
    reader.change({.font_size = 20});
    CHECK(1012 * 32 - reader.scrolled() == doctest::Approx(height));
    reader.change({});
    CHECK(reader.scrolled() == before);
}

TEST_CASE("bigger letters at the start of a text stay at its start") {
    Reader reader(many_lines(200));
    reader.change({.font_size = 20});
    CHECK(reader.scrolled() == 0);
    reader.change({});
    reader.run("find"); // its bar comes over the first lines, which can be scrolled out from under it
    const float with_bar = reader.scrolled();
    reader.change({.font_size = 20});
    reader.change({});
    CHECK(reader.scrolled() == with_bar);
}

TEST_CASE("bigger letters leave the same letters at the left edge") {
    std::string line;
    for (int i = 0; i < 100; ++i) line += "word ";
    Reader reader(line + "\nshort");
    reader.wheel(-10, 0);
    const int before = reader.start_of_row(0).column;
    REQUIRE(before > 20);
    reader.change({.font_size = 20});
    CHECK(std::abs(reader.start_of_row(0, 20).column - before) <= 1);
}

TEST_CASE("a panel that opens below does not hide the line somebody writes in") {
    Reader reader(many_lines(300));
    reader.caret_to({17, 0});
    REQUIRE(reader.scrolled() == 0);
    reader.resize(800, 150);
    CHECK(reader.caret_in(150));
    // A caret that is far away stays there: somebody only reads.
    reader.resize(800, 420);
    reader.scroll_to(200);
    reader.resize(800, 150);
    CHECK(reader.first_line() == 200);
}

TEST_CASE("the start of the lines stays in a window that gets narrower") {
    Reader reader(std::string(90, 'a'));
    reader.press(keys::kEnd);
    reader.resize(300, 420);
    CHECK(reader.start_of_row(0) == Position{0, 0});
}

TEST_CASE("lines that go on below keep their place in a narrower window") {
    Reader reader(many_paragraphs(200), {.wrap = true});
    reader.scroll_to(100);
    for (const float width : {500.0f, 300.0f, 900.0f, 800.0f}) {
        reader.resize(width, 420);
        CHECK(reader.first_line() == 100);
    }
    // In the middle of a paragraph the same words stay at the top.
    reader.ui.set_scroll_offset("test/scroll", reader.scrolled() + 3 * 21);
    reader.build();
    const Position before = reader.start_of_row(0);
    REQUIRE(before.line == 100);
    REQUIRE(before.column > 0);
    reader.resize(450, 420);
    CHECK(reader.start_of_row(0).column <= before.column);
    CHECK(reader.start_of_row(0).line == 100);
    CHECK(reader.start_of_row(1).column > before.column);
}

TEST_CASE("typing in a line that begins above the window does not scroll") {
    Reader reader(many_paragraphs(20), {.wrap = true});
    reader.ui.set_scroll_offset("test/scroll", 9 * 21 + 4);
    reader.build();
    REQUIRE(reader.start_of_row(0).column > 0);
    REQUIRE(reader.start_of_row(3).line == reader.start_of_row(0).line);
    reader.caret_to(reader.start_of_row(3));
    const float before = reader.scrolled();
    reader.type("abc");
    CHECK(reader.scrolled() == before);
}

TEST_CASE("a function folded from its middle leaves its first line at the top") {
    std::string text = many_lines(100) + "def long():\n";
    for (int i = 0; i < 100; ++i) text += "    a = " + std::to_string(i) + "\n";
    Reader reader(text + "\n" + many_lines(100));
    reader.scroll_to(150);
    reader.click_pixel(guoi::editor::sizes_for(13, reader.document.text().line_count()).bar + 1, 100);
    CHECK(reader.first_line() == 100);
    CHECK(reader.start_of_row(1).line == 201); // all else of it is folded
}

TEST_CASE("folding and opening everything stays at the function somebody reads") {
    Reader reader(many_functions(200));
    reader.scroll_to(502); // in the middle of f100
    reader.run("fold_all");
    CHECK(reader.first_line() == 500);
    reader.run("unfold_all");
    CHECK(reader.first_line() == 500);
}

TEST_CASE("the function with the caret does not move when everything is folded and opened again") {
    Reader reader(many_functions(200));
    reader.scroll_to(502);
    reader.caret_to({512, 4});
    const float before = reader.pixel({512, 0}).second;
    reader.run("fold_all");
    REQUIRE(reader.view.caret().line == 510);
    CHECK(reader.pixel({510 / 5 * 2, 0}).second == doctest::Approx(before)); // two rows are left of each function
    reader.run("unfold_all");
    CHECK(reader.pixel({510, 0}).second == doctest::Approx(before));
}

TEST_CASE("a part that opens above the window moves nothing in it") {
    std::string text = many_functions(100);
    text.replace(text.find("b = 2"), 5, "apple"); // in f0
    const std::string::size_type later = text.find("b = 2", text.find("def f60"));
    Reader reader(text.replace(later, 5, "apple"));
    reader.caret_to({2, 0});
    reader.run("fold");
    reader.caret_to({302, 6});
    reader.scroll_to(295);
    reader.run("next_match"); // selects the word
    reader.run("all_matches");
    CHECK(reader.document.cursors().size() == 2);
    CHECK_FALSE(reader.document.cursors().front().empty());
    CHECK(reader.first_line() == 295);
}

TEST_CASE("switching to lines that go on below goes back to the left edge") {
    Reader reader(std::string(400, 'a') + "\nshort");
    reader.wheel(-10, 0);
    REQUIRE(reader.start_of_row(0).column > 20);
    reader.change({.wrap = true});
    CHECK(reader.start_of_row(0) == Position{0, 0});
}

TEST_CASE("a long line that is gone leaves no empty window") {
    Reader reader(std::string(400, 'a') + "\nshort");
    reader.wheel(-10, 0);
    reader.document.replace_all(guoi::text::Text("all\nshort"));
    reader.build();
    // At once: nobody asks for another drawing.
    const std::vector<std::string> rows = reader.written();
    CHECK(std::find(rows.begin(), rows.end(), "short") != rows.end());
    CHECK(reader.start_of_row(1) == Position{1, 0});
}

TEST_CASE("lines that a server puts above the caret do not push it out of the window") {
    Reader reader(many_lines(300));
    reader.scroll_to(100);
    reader.caret_to({115, 0});
    REQUIRE(reader.first_line() == 100);
    std::string added;
    for (int i = 0; i < 40; ++i) added += "new\n";
    reader.view.apply({{{{110, 0}, {110, 0}}, added}});
    reader.build();
    CHECK(reader.view.caret().line == 155);
    CHECK(reader.caret_in(420));
}

TEST_CASE("the text stays while somebody deletes lines until it fits into the window") {
    Reader reader(many_lines(25));
    reader.caret_to({24, 0});
    reader.scroll_to(10);
    for (int i = 0; i < 8; ++i) reader.run("delete_line");
    CHECK(reader.first_line() == 10);
    CHECK(reader.caret_in(420));
    reader.press(keys::kUp, 0, 9); // above the first line that is seen
    CHECK(reader.first_line() < 10);
}

TEST_CASE("a text that another program made short enough to fit is seen from its start") {
    Reader reader(many_lines(25));
    reader.caret_to({24, 0});
    reader.scroll_to(10);
    reader.document.replace_all(guoi::text::Text(many_lines(12)));
    reader.build();
    CHECK(reader.scrolled() == 0);
}

TEST_CASE("the text stays while the end of the longest line gets shorter") {
    Reader reader(std::string(400, 'a') + "\nshort");
    reader.press(keys::kEnd);
    const int left = reader.start_of_row(0).column;
    REQUIRE(left > 200);
    reader.press(keys::kBackspace, 0, 5);
    reader.press(keys::kLeft, 0, 5);
    reader.press(keys::kDelete, 0, 5);
    CHECK(reader.start_of_row(0).column == left);
    reader.wheel(-1, 0); // there is nothing more to see on the right
    CHECK(reader.start_of_row(0).column == left);
    reader.wheel(1, 0);
    CHECK(reader.start_of_row(0).column == left - 6);
}

TEST_CASE("typing in the middle of a long line does not move the text sideways") {
    Reader reader(std::string(400, 'a') + "\nshort");
    reader.wheel(-40, 0);
    const int left = reader.start_of_row(0).column;
    REQUIRE(left > 60);
    reader.caret_to({0, left + 30});
    REQUIRE(reader.start_of_row(0).column == left);
    reader.type("b");
    CHECK(reader.start_of_row(0).column == left);
    reader.press(keys::kLeft);
    CHECK(reader.start_of_row(0).column == left);
    reader.run("undo");
    CHECK(reader.start_of_row(0).column == left);
    // Both before the next drawing.
    reader.view.insert("b");
    reader.wheel(-1, 0);
    CHECK(reader.start_of_row(0).column == left + 6);
}
