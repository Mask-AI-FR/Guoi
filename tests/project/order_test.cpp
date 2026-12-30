// The order of names in every list.
#include "project/order.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <string>
#include <vector>

using guoi::project::comes_before;
using Names = std::vector<std::string>;

namespace {

Names in_order(Names names) {
    std::ranges::sort(names, comes_before);
    return names;
}

} // namespace

TEST_CASE("names are in the order a person expects") {
    const Names wanted{"deploy.sh", "Dockerfile", "\u00e9cole.txt", "file2.txt", "file10.txt", "file010b.txt", "zero.txt"};
    CHECK(in_order({wanted.rbegin(), wanted.rend()}) == wanted);
}

// Some systems write an accent as a sign of its own after the letter. Before a
// number such a name once kept the sorting busy for ever.
TEST_CASE("numbers count as numbers after a loose accent too") {
    const Names wanted{"Proce\u0301de\u03011.txt", "Proce\u0301de\u03012.txt", "Proce\u0301de\u030110.txt"};
    CHECK(in_order({wanted.rbegin(), wanted.rend()}) == wanted);
}

// Sorting may crash when an order contradicts itself, and names come from
// anywhere: with loose accents, with bytes that are no text, with many zeros.
TEST_CASE("any names at all have one firm order") {
    const Names pieces{"a", "A", "\u00e9", "e\u0301", "\u0301", "0", "00", "1", "9", "10", "-", ".", "\u00df", "\xE0\x80\xB1", "\xFF"};
    std::mt19937 random(7);
    Names names;
    for (int i = 0; i < 200; ++i) {
        std::string name;
        for (std::size_t left = random() % 5 + 1; left > 0; --left) name += pieces[random() % pieces.size()];
        names.push_back(name);
    }
    names = in_order(names);
    int wrong = 0;
    for (std::size_t i = 0; i < names.size(); ++i) {
        for (std::size_t k = i; k < names.size(); ++k) wrong += comes_before(names[k], names[i]) ? 1 : 0;
    }
    CHECK(wrong == 0);
}
