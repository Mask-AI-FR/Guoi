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

TEST_CASE("small moves inside a file are not places of their own") {
    Trail trail;
    trail.leave({"/a", {100, 0}});
    trail.leave({"/a", {102, 0}});
    const auto spot = trail.back({"/a", {300, 0}});
    REQUIRE(spot);
    CHECK(spot->at.line == 102);
    CHECK_FALSE(trail.can_go_back());
}
