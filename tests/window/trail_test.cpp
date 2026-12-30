#include "window/trail.hpp"

#include <doctest/doctest.h>

using guoi::window::Spot;
using guoi::window::Trail;

TEST_CASE("back leads to where one was, forward leads back again") {
    Trail trail;
    trail.leave({"/a", {10, 0}});
    trail.leave({"/b", {20, 0}});
    auto spot = trail.back({"/c", {30, 0}});
    REQUIRE(spot);
    CHECK(spot->path == "/b");
    spot = trail.back(*spot);
    REQUIRE(spot);
    CHECK(spot->path == "/a");
    CHECK_FALSE(trail.back(*spot));
    spot = trail.forward(*spot);
    REQUIRE(spot);
    CHECK(spot->path == "/b");
    spot = trail.forward(*spot);
    REQUIRE(spot);
    CHECK(spot->path == "/c");
}

TEST_CASE("a jump forgets what was ahead") {
    Trail trail;
    trail.leave({"/a", {0, 0}});
    REQUIRE(trail.back({"/b", {0, 0}}));
    trail.leave({"/a", {0, 0}});
    CHECK_FALSE(trail.can_go_forward());
}

TEST_CASE("a jump inside the lines on screen leads back to exactly where it began") {
    Trail trail;
    trail.leave({"/a", {1, 0}});
    trail.leave({"/a", {16, 18}});
    auto spot = trail.back({"/a", {16, 36}});
    REQUIRE(spot);
    CHECK(spot->at == guoi::text::Position{16, 18});
    spot = trail.forward(*spot);
    REQUIRE(spot);
    CHECK(spot->at == guoi::text::Position{16, 36});
}

TEST_CASE("a line one left twice in a row is one place, and where one is already is none") {
    Trail trail;
    trail.leave({"/a", {100, 0}});
    trail.leave({"/a", {102, 0}});
    trail.leave({"/a", {102, 7}});
    trail.leave({"/a", {300, 0}});
    auto spot = trail.back({"/a", {300, 0}});
    REQUIRE(spot);
    CHECK(spot->at == guoi::text::Position{102, 7});
    spot = trail.back(*spot);
    REQUIRE(spot);
    CHECK(spot->at.line == 100);
    CHECK_FALSE(trail.can_go_back());
}
