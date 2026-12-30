#include "git/diff_rows.hpp"

#include <doctest/doctest.h>

#include <random>

using namespace guoi::git;

namespace {

// Only what the rows need to know: where the texts differ, and how long they are.
Comparison places(std::vector<Block> blocks, std::size_t before, std::size_t now) {
    Comparison out;
    out.blocks = std::move(blocks);
    out.before.resize(before);
    out.now.resize(now);
    return out;
}

std::shared_ptr<const Comparison> texts(const std::string& before, const std::string& now) {
    Versions versions;
    versions.before = guoi::text::Text(before);
    versions.now = guoi::text::Text(now);
    return compare(std::move(versions));
}

// The lines of one text in the order of the rows, a gap with all it stands for.
std::vector<int> lines_of(const std::vector<Row>& rows, int Row::* side) {
    std::vector<int> out;
    for (const Row& row : rows) {
        for (int i = 0; row.*side >= 0 && i < std::max(row.hidden, 1); ++i) out.push_back(row.*side + i);
    }
    return out;
}

std::vector<int> count_to(std::size_t end) {
    std::vector<int> out(end);
    for (std::size_t i = 0; i < end; ++i) out[i] = static_cast<int>(i);
    return out;
}

int gaps(const std::vector<Row>& rows) {
    int out = 0;
    for (const Row& row : rows) out += row.kind == RowKind::gap ? 1 : 0;
    return out;
}

} // namespace

TEST_CASE("three equal lines stand around a change, the others behind one row") {
    // Line 20 of 100 was replaced by two.
    const std::vector<Row> rows = rows_of(places({{20, 1, 20, 2}}, 100, 101), {});
    REQUIRE(rows.size() == 1 + 3 + 1 + 2 + 3 + 1);
    CHECK(rows.front() == Row{RowKind::gap, 0, 0, 17});
    CHECK(rows[1] == Row{RowKind::same, 17, 17, 0});
    CHECK(rows[4] == Row{RowKind::removed, 20, -1, 0});
    CHECK(rows[5] == Row{RowKind::added, -1, 20, 0});
    CHECK(rows[6] == Row{RowKind::added, -1, 21, 0});
    CHECK(rows[7] == Row{RowKind::same, 21, 22, 0});
    CHECK(rows.back() == Row{RowKind::gap, 24, 25, 76});
}

TEST_CASE("a row that would hide one or two lines shows them instead") {
    CHECK(gaps(rows_of(places({{5, 1, 5, 1}}, 11, 11), {})) == 0);  // two before, two after
    CHECK(gaps(rows_of(places({{6, 1, 6, 1}}, 11, 11), {})) == 1);  // three before
    CHECK(gaps(rows_of(places({{0, 1, 0, 1}, {9, 1, 9, 1}}, 10, 10), {})) == 0); // eight between two changes
    CHECK(gaps(rows_of(places({{0, 1, 0, 1}, {10, 1, 10, 1}}, 11, 11), {})) == 1);
}

TEST_CASE("an opened row shows all of its lines and leaves the others closed") {
    const std::vector<Block> blocks = {{20, 1, 20, 1}, {60, 1, 60, 1}};
    const std::vector<Row> closed = rows_of(places(blocks, 100, 100), {});
    REQUIRE(gaps(closed) == 3);
    const std::vector<Row> open = rows_of(places(blocks, 100, 100), {24}); // the first line of the row in the middle
    CHECK(gaps(open) == 2);
    CHECK(open.size() == closed.size() - 1 + 33);
}

TEST_CASE("nothing around it is hidden when all of a file is new or gone") {
    CHECK(rows_of(places({{0, 0, 0, 3}}, 0, 3), {}).size() == 3);
    CHECK(rows_of(places({{0, 3, 0, 0}}, 3, 0), {}).size() == 3);
}

TEST_CASE("the keys go to the start of the next and of the previous change") {
    const std::vector<Row> rows = rows_of(places({{20, 2, 20, 1}, {60, 0, 59, 1}}, 100, 100), {});
    const int first = next_change(rows, -1);
    REQUIRE(first == 4);
    CHECK(rows[4].kind == RowKind::removed);
    const int second = next_change(rows, first);
    REQUIRE(second > 7);
    CHECK(rows[static_cast<std::size_t>(second)] == Row{RowKind::added, -1, 59, 0});
    CHECK(next_change(rows, second) == -1);
    CHECK(previous_change(rows, second) == first);
    CHECK(previous_change(rows, first) == -1);
    CHECK(previous_change(rows, first + 2) == first); // from inside a change to its own start
    CHECK(next_change({}, -1) == -1);
}

TEST_CASE("side by side, an old line stands beside the new one it became") {
    const auto both = texts("one\ntwo\nprice of bread is 3\nthree\n", "one\ntwo\n# from Monday on\nprice of bread is 4\nthree\n");
    const std::vector<Row> rows = rows_side_by_side(*both, {});
    REQUIRE(rows.size() == 5);
    CHECK(rows[1] == Row{RowKind::same, 1, 1, 0});
    CHECK(rows[2] == Row{RowKind::changed, -1, 2, 0}); // nothing was there before
    CHECK(rows[3] == Row{RowKind::changed, 2, 3, 0});
    CHECK(rows[4] == Row{RowKind::same, 3, 4, 0});
}

TEST_CASE("side by side, lines that have nothing in common share a row all the same") {
    const std::vector<Row> rows = rows_side_by_side(places({{0, 3, 0, 1}}, 3, 1), {});
    REQUIRE(rows.size() == 3);
    CHECK(rows[0] == Row{RowKind::changed, 0, 0, 0});
    CHECK(rows[1] == Row{RowKind::changed, 1, -1, 0});
    CHECK(rows[2] == Row{RowKind::changed, 2, -1, 0});
}

TEST_CASE("both ways of showing have every line of both texts once and in order") {
    std::mt19937 dice(7);
    const auto some_text = [&dice] {
        static const std::vector<std::string> kWords = {"bread", "cake", "pie", "flour and water", "flour and milk"};
        std::string out;
        for (unsigned i = dice() % 40; i > 0; --i) out += kWords[dice() % kWords.size()] + "\n";
        return out;
    };
    for (int i = 0; i < 300; ++i) {
        const auto both = texts(some_text(), some_text());
        for (const std::vector<Row>& rows : {rows_of(*both, {}), rows_side_by_side(*both, {})}) {
            CHECK(lines_of(rows, &Row::before) == count_to(both->before.size()));
            CHECK(lines_of(rows, &Row::now) == count_to(both->now.size()));
        }
    }
}

TEST_CASE("a change is found again after the rows were made in the other way") {
    const auto both = texts("one\nprice of bread is 3\ntwo\n", "one\n# new\nprice of bread is 4\ntwo\n");
    const std::vector<Row> below = rows_of(*both, {});
    const std::vector<Row> beside = rows_side_by_side(*both, {});
    REQUIRE(next_change(below, -1) == 1);
    CHECK(find_change(beside, below[1]) == 1); // the start of it, though the old line stands in the second row
    CHECK(end_of_change(beside, 1) == 2);
    CHECK(find_change(beside, {RowKind::changed, 40, -1, 0}) == -1);
}
