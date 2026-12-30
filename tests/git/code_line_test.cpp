#include "git/code_line.hpp"
#include "git/comparison.hpp"
#include "look/tokens.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using namespace guoi::git;

namespace {

std::string joined(const CodeText& text) {
    std::string out;
    for (const bamboo::TextRun& run : text.runs) out += run.text;
    return out;
}

} // namespace

TEST_CASE("a tab goes to the next stop, not always four cells on") {
    CHECK(code_text("\tif", {}).text == "    if");
    CHECK(code_text("ab\tc", {}).text == "ab  c");
    CHECK(code_text("abcd\tc", {}).text == "abcd    c");
}

TEST_CASE("the pieces with colours are together the whole line") {
    const std::vector<syntax::Span> colours = {{0, 3, syntax::Kind::keyword}, {4, 9, syntax::Kind::function}};
    const CodeText text = code_text("def total():", colours);
    CHECK(joined(text) == text.text);
    REQUIRE(text.runs.size() == 4);
    CHECK(text.runs[0].text == "def");
    CHECK(text.runs[2].text == "total");
}

TEST_CASE("colours that do not fit the line do no harm") {
    const std::vector<syntax::Span> colours = {{2, 40, syntax::Kind::string}, {1, 3, syntax::Kind::string}, {50, 60, syntax::Kind::string}};
    CHECK(joined(code_text("abcd", colours)) == "abcd");
}

TEST_CASE("a mark covers the cells of the changed word, also after a tab and with wide letters") {
    const Cells after_tab = cells_of("\tint(x)", {1, 4});
    CHECK(after_tab.from == 4);
    CHECK(after_tab.to == 7);
    const Cells wide = cells_of("\u65E5\u672C x", {0, 6}); // two letters of two cells
    CHECK(wide.to == 4);
}

TEST_CASE("a change cannot hide what it does") {
    const std::string line = "\tok = 1 \u202E\u2066# == 2\u2069";
    CHECK(code_text(line, {}).text == "    ok = 1 \uFFFD\uFFFD# == 2\uFFFD");
    CHECK(cells_of(line, {0, static_cast<int>(line.size())}).to == 20); // a mark behind it stays where the word is
}

TEST_CASE("a very long line is cut between two letters and says so") {
    std::string line;
    while (line.size() < 2 * static_cast<std::size_t>(kLongestShown)) line += "\u20AC";
    const CodeText text = code_text(line, {});
    CHECK(text.text.size() <= static_cast<std::size_t>(kLongestShown) + 3);
    CHECK(text.text.ends_with("\u20AC\u2026"));
}
