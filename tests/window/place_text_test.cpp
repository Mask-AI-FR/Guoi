#include "window/place_text.hpp"

#include <doctest/doctest.h>

using guoi::text::Position;
using guoi::window::parse_place;

TEST_CASE("a line and a column after the name lead to that place") {
    CHECK(parse_place("main.go:12").path == "main.go");
    CHECK(parse_place("main.go:12").at->start == Position{11, 0});
    CHECK(parse_place("src/main.go:12:4").at->start == Position{11, 3});
    CHECK(parse_place("src/main.go:12:4").path == "src/main.go");
    CHECK(parse_place("main.go:12:").at->start == Position{11, 0});
}

TEST_CASE("a name without a number stays as it is") {
    CHECK(parse_place("main.go").path == "main.go");
    CHECK_FALSE(parse_place("main.go").at);
    CHECK(parse_place("notes: monday").path == "notes: monday");
    CHECK(parse_place("a:99999999999999").path == "a:99999999999999");
    CHECK(parse_place(":12").path == ":12");
    CHECK(parse_place("").path.empty());
}
