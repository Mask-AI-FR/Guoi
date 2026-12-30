#include "syntax/open_file.hpp"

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
