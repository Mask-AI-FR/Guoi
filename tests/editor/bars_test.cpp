#include "editor/bars.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace guoi::editor;
using guoi::syntax::Fold;
using guoi::syntax::Symbol;
using guoi::syntax::SymbolKind;
using guoi::text::Text;

namespace {

Symbol symbol(SymbolKind kind, int first_line, int last_line, int depth = 0) { return {"name", kind, {}, first_line, last_line, depth}; }

// The bars as numbers of lines: "0-3 5 7-9".
std::string shown(const std::vector<Bar>& bars) {
    std::string out;
    for (const Bar& bar : bars) {
        out += (out.empty() ? "" : " ") + std::to_string(bar.first_line);
        if (bar.last_line > bar.first_line) out += "-" + std::to_string(bar.last_line);
    }
    return out;
}

const Text kTenLines("0\n1\n2\n3\n4\n5\n6\n7\n8\n9");

} // namespace

TEST_CASE("every function has a bar of its own, what is between them has none") {
    const std::vector<Symbol> symbols = {symbol(SymbolKind::constant, 0, 0), symbol(SymbolKind::function, 1, 3), symbol(SymbolKind::function, 5, 8)};
    CHECK(shown(bars(symbols, {}, kTenLines, {0, 9})) == "1-3 5-8");
    CHECK(shown(bars(symbols, {}, kTenLines, {4, 9})) == "5-8"); // only what is in the window
}

TEST_CASE("a class is cut where its functions are, and a click on it folds all of it") {
    const Text text("class Order:\n    name = 1\n\n    def a(self):\n        pass\n\n    def b(self):\n        pass\n    last = 2\n");
    const std::vector<Symbol> symbols = {symbol(SymbolKind::type, 0, 8), symbol(SymbolKind::method, 3, 4, 1), symbol(SymbolKind::method, 6, 7, 1)};
    const std::vector<Bar> all = bars(symbols, {}, text, {0, 9});
    CHECK(shown(all) == "0-2 3-4 6-7 8"); // nothing beside the empty line between two functions
    CHECK(all.front().whole == Fold{0, 8});
    CHECK(all[1].whole == Fold{3, 4});
    REQUIRE(bar_at(all, 7) != nullptr);
    CHECK(bar_at(all, 7)->first_line == 6);
    CHECK(bar_at(all, 5) == nullptr);
}

TEST_CASE("what stands before the name is beside the bar, but the name is what stays when it is folded") {
    Symbol decorated = symbol(SymbolKind::type, 2, 8);
    decorated.name_range = {{4, 6}, {4, 10}};
    const std::vector<Bar> all = bars({decorated}, {}, kTenLines, {0, 9});
    CHECK(shown(all) == "2-8");
    CHECK(all.front().whole == Fold{4, 8});
}

TEST_CASE("a function inside a function belongs to the outer one") {
    const std::vector<Symbol> symbols = {symbol(SymbolKind::function, 0, 6), symbol(SymbolKind::function, 2, 4, 1), symbol(SymbolKind::function, 8, 9)};
    CHECK(shown(bars(symbols, {}, kTenLines, {0, 9})) == "0-6 8-9");
}

TEST_CASE("a file without functions has a bar for every part that can be folded, a text one for every heading") {
    CHECK(shown(bars({}, {{1, 8}, {3, 5}}, kTenLines, {0, 9})) == "1-2 3-5 6-8");
    const std::vector<Symbol> headings = {symbol(SymbolKind::heading, 0, 9), symbol(SymbolKind::heading, 4, 9, 1)};
    CHECK(shown(bars(headings, {{0, 2}}, kTenLines, {0, 9})) == "0-3 4-9");
}

TEST_CASE("symbols that make no sense do no harm") {
    // The text is newer than what is known about it.
    const std::vector<Symbol> symbols = {symbol(SymbolKind::function, 3, 40), symbol(SymbolKind::type, 5, 2), symbol(SymbolKind::function, 60, 70)};
    CHECK(shown(bars(symbols, {}, kTenLines, {0, 9})) == "3-40");
    CHECK(bars({}, {}, Text(), {0, 0}).empty());
}
