#include "editor/places.hpp"

#include <doctest/doctest.h>

#include <random>
#include <string>

using namespace guoi::editor;
using guoi::text::Edit;
using guoi::text::Position;
using guoi::text::Text;

TEST_CASE("a place moves along with text put in or taken out before it") {
    const Moves moves({{2, 0, "abc"}, {5, 3, "z"}});
    CHECK(moves(1) == 1);
    CHECK(moves(2) == 5);
    CHECK(moves(2, Stick::before) == 2);
    CHECK(moves(4) == 7);
    CHECK(moves(5) == 8);
    CHECK(moves(6) == 9);                 // inside what is replaced: behind the new text
    CHECK(moves(6, Stick::before) == 8);  // or before it
    CHECK(moves(8) == 9);
    CHECK(moves(10) == 11);
}

TEST_CASE("edits that make no sense are cut, never a crash") {
    const auto edits = in_order({{4, 10, "x"}, {2, 5, "y"}, {99, 1, "end"}, {3, 0, ""}}, 6);
    REQUIRE(edits.size() == 3);
    CHECK(edits[0].at == 2);
    CHECK(edits[0].removed == 4);
    CHECK(edits[1].at == 6);
    CHECK(edits[1].removed == 0);
    CHECK(edits[2].inserted == "end");
}

TEST_CASE("two insertions at one place keep their order") {
    const auto edits = in_order({{3, 2, "gone"}, {3, 0, "first"}, {3, 0, "second"}}, 9);
    REQUIRE(edits.size() == 3);
    CHECK(edits[0].inserted == "first");
    CHECK(edits[1].inserted == "second");
    CHECK(edits[2].removed == 2);
}

TEST_CASE("places in lines move the same way as places in bytes") {
    std::mt19937 random(3);
    Text text("one\ntwo\nthree\n\nfour");
    for (int i = 0; i < 2000; ++i) {
        const std::size_t at = random() % (text.size() + 1);
        const std::size_t place = random() % (text.size() + 1);
        const Edit edit{at, random() % 6, i % 3 == 0 ? "a\nb" : (i % 3 == 1 ? "" : "xy")};
        const auto [after, change] = text.apply(edit);
        for (const Stick stick : {Stick::before, Stick::behind}) {
            const Position moved_line = moved(text.position(place), change, stick);
            CHECK(after.offset(moved_line) == moved(place, change, stick));
            CHECK(after.position(after.offset(moved_line)) == moved_line);
        }
        text = after;
    }
}
