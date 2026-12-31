#include "syntax/open_file.hpp"
#include "syntax/work.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using text::Position;
using text::Range;
using File = test::OpenFile;

namespace {

// Puts the caret in front of a sign and says where the partner of the bracket
// there is, as "line:column" counted from 1.
std::string partner(const File& file, Position caret) {
    const auto pair = file.colours.brackets(caret);
    if (!pair) return "none";
    const Position other = pair->first.start == caret || pair->first.end == caret ? pair->second.start : pair->first.start;
    return std::to_string(other.line + 1) + ":" + std::to_string(other.column + 1);
}

std::string times(int count, std::string_view piece) {
    std::string out;
    for (int i = 0; i < count; ++i) out += piece;
    return out;
}

// What the window has to do for the bracket at a place and for a selection
// that grows twelve times from there. It looks at a few thousand lines at most,
// so with a checker it takes its time in a small file too.
constexpr double kMostWork = 200 * test::kSlower;
double work_at(const File& file, Position caret) {
    const double begun = test::milliseconds_of(CLOCK_THREAD_CPUTIME_ID);
    (void)file.colours.brackets(caret);
    Range range{caret, caret};
    for (int i = 0; i < 12; ++i) range = file.colours.grow(range);
    return test::milliseconds_of(CLOCK_THREAD_CPUTIME_ID) - begun;
}

} // namespace

TEST_CASE("the bracket that belongs to the one at the caret") {
    File file("python", "call(a[0], \")\", {\n    'é': (1, 2),\n})\nif a < b > c: pass\n");
    platform::settle();
    CHECK(partner(file, {0, 4}) == "3:2");
    CHECK(partner(file, {0, 5}) == "3:2"); // behind it works too
    CHECK(partner(file, {0, 6}) == "1:9");
    CHECK(partner(file, {2, 0}) == "1:17");
    CHECK(partner(file, {2, 2}) == "1:5");
    CHECK(partner(file, {0, 1}) == "none");
    // A bracket in a text belongs to no bracket of the code.
    CHECK(partner(file, {0, 13}) == "none");
    // "<" is only a bracket where the language says so.
    CHECK(partner(file, file.find("<")) == "none");
    File code("cpp", "std::vector<int> a;\n");
    platform::settle();
    CHECK(partner(code, code.find("<")) == "1:16");
}

TEST_CASE("brackets are found in plain text and right after an edit") {
    File plain("plaintext", "a (b [c] d\n) e\n(\n");
    CHECK(partner(plain, {0, 2}) == "2:1");
    CHECK(partner(plain, {0, 5}) == "1:8");
    CHECK(partner(plain, {2, 0}) == "none");
    File file("python", "a = (1)\n");
    platform::settle();
    file.edit(0, 0, "long_");
    CHECK(partner(file, {0, 9}) == "1:12");
    // A bracket that was just removed belongs to nothing, whatever stands there now.
    file.edit(11, 1, "");
    CHECK(partner(file, {0, 9}) == "none");
    file.edit(11, 0, "]");
    CHECK(partner(file, {0, 9}) == "none");
    file.edit(12, 0, " + 2)");
    CHECK(partner(file, {0, 9}) == "1:17");
}

TEST_CASE("growing goes from the word to the whole file, a bit more each time") {
    File file("python", "import a\n\ndef total(order):\n    return add(order.price, 1)\n");
    platform::settle();
    const Position caret = file.find("price");
    Range range{caret, caret};
    std::vector<std::string> steps;
    for (int i = 0; i < 20; ++i) {
        const Range next = file.colours.grow(range);
        if (next == range) break;
        steps.push_back(file.text.slice(file.text.offset(next.start), file.text.offset(next.end)));
        range = next;
    }
    REQUIRE(steps.size() >= 7);
    CHECK(steps[0] == "price");
    CHECK(steps[1] == "order.price");
    CHECK(steps[2] == "order.price, 1");
    CHECK(steps[3] == "(order.price, 1)");
    CHECK(steps[4] == "add(order.price, 1)");
    CHECK(steps[5] == "return add(order.price, 1)");
    CHECK(steps.back() == file.text.str());
    for (std::size_t i = 1; i < steps.size(); ++i) CHECK(steps[i].size() > steps[i - 1].size());
}

TEST_CASE("growing works without a parser too") {
    File file("plaintext", "one two\nthree four\n\nfive\n");
    Range range = file.colours.grow({{0, 5}, {0, 5}});
    CHECK(range == Range{{0, 4}, {0, 7}});
    range = file.colours.grow(range);
    CHECK(range == Range{{0, 0}, {0, 7}});
    range = file.colours.grow(range);
    CHECK(range == Range{{0, 0}, {1, 10}});
    range = file.colours.grow(range);
    CHECK(range == Range{{0, 0}, {4, 0}});
    CHECK(file.colours.grow(range) == range);
}

TEST_CASE("a table with thousands of rows is no paragraph, so the selection grows from the row to the whole file") {
    const File file("plaintext", times(3'000, "1 2\n"));
    CHECK(file.colours.grow({{1'500, 0}, {1'500, 3}}) == Range{{0, 0}, {3'000, 0}});
}

TEST_CASE("growing takes the word first, also when the caret stands behind it") {
    File file("python", "add(order.price, 1)\n");
    platform::settle();
    const auto step = [&](int column) {
        const Range range = file.colours.grow({{0, column}, {0, column}});
        return file.text.slice(file.text.offset(range.start), file.text.offset(range.end));
    };
    CHECK(step(15) == "price");
    CHECK(step(12) == "price");
    CHECK(step(10) == "price");
    CHECK(step(9) == "order");
    CHECK(step(3) == "add");
}

TEST_CASE("growing leaves out the spaces around a line, and a line of spaces is no step") {
    const File file("plaintext", "one\n  two (2)  \n    \n");
    CHECK(file.colours.grow({{1, 7}, {1, 8}}) == Range{{1, 2}, {1, 9}});
    CHECK(file.colours.grow({{2, 1}, {2, 1}}) == Range{{0, 0}, {2, 4}});
}

// The window waits for these answers.
TEST_CASE("a file that is nested very deep holds nobody up") {
    const int levels = 20'000 / test::kSlower;
    const double begun = test::milliseconds_of(CLOCK_PROCESS_CPUTIME_ID);
    File file("json", times(levels, "[\n") + times(levels, "]\n"));
    platform::settle();
    CHECK(test::milliseconds_of(CLOCK_PROCESS_CPUTIME_ID) - begun < 5000);
    // The innermost pair has nothing between its two lines.
    CHECK(file.colours.folds().size() == static_cast<std::size_t>(levels - 1));
    CHECK(partner(file, {levels - 1, 0}) == std::to_string(levels + 1) + ":1");
    CHECK(work_at(file, {levels - 1, 0}) < kMostWork);
}

TEST_CASE("functions inside of functions are found, nine hundred levels deep, and quickly") {
    const int levels = 900 / test::kSlower;
    const double begun = test::milliseconds_of(CLOCK_PROCESS_CPUTIME_ID);
    File file("javascript", times(levels, "function inner() {\n") + times(levels, "}\n"));
    platform::settle();
    CHECK(test::milliseconds_of(CLOCK_PROCESS_CPUTIME_ID) - begun < 5000);
    CHECK(file.colours.symbols().size() == static_cast<std::size_t>(levels));
}

TEST_CASE("brackets and growing are quick where a mistake puts everything into one place") {
    const int count = 20'000 / test::kSlower;
    // The first "[" is never closed.
    File file("python", "x = [\n" + times(count, "    call(a, [1, 2]),\n"));
    platform::settle();
    CHECK(partner(file, {count / 2, 12}) == std::to_string(count / 2 + 1) + ":18");
    CHECK(partner(file, {0, 4}) == "none");
    for (const Position caret : {Position{0, 4}, Position{count / 2, 8}, Position{count, 12}}) CHECK(work_at(file, caret) < kMostWork);
}

TEST_CASE("the partner of a bracket is looked for in long lines too, but not forever") {
    const std::string line = std::string(10'000, 'a') + "\n";
    const File near("plaintext", "(\n" + times(50, line) + ")\n");
    const File far("plaintext", "(\n" + times(200, line) + ")\n");
    CHECK(partner(near, {0, 0}) == "52:1");
    CHECK(partner(far, {0, 0}) == "none");
}

// On nearly every level of this chain tree-sitter keeps a pattern that has
// begun, and it goes through all of them at every node. It never came to an end.
TEST_CASE("a chain of a hundred thousand calls does not keep the computer busy for hours") {
    const double begun = test::milliseconds_of(CLOCK_PROCESS_CPUTIME_ID);
    File file("javascript", "call\n" + times(1'000 / test::kSlower, times(100, "(\"a\") ") + "\n"));
    platform::settle();
    CHECK(test::milliseconds_of(CLOCK_PROCESS_CPUTIME_ID) - begun < 5000);
    CHECK(file.kind(1, "\"a\"") == syntax::Kind::string);
}
