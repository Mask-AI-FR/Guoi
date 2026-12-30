#include "window/indent.hpp"

#include <doctest/doctest.h>

using guoi::text::Text;
using guoi::window::Indent;
using guoi::window::guess_indent;

TEST_CASE("a file goes on with the indent it has") {
    const Indent usual{false, 4};
    CHECK(guess_indent(Text("if a:\n  b\n  if c:\n    d\n"), usual) == Indent{false, 2});
    CHECK(guess_indent(Text("if a:\n    b\n    if c:\n        d\n"), Indent{false, 2}) == Indent{false, 4});
    CHECK(guess_indent(Text("func a() {\n\tb()\n\tc()\n}\n"), usual) == Indent{true, 4});
}

TEST_CASE("a file without indents takes the usual one of its language") {
    CHECK(guess_indent(Text("a\nb\n"), Indent{true, 4}) == Indent{true, 4});
    CHECK(guess_indent(Text(""), Indent{false, 2}) == Indent{false, 2});
}

TEST_CASE("comment blocks do not count as an indent of one") {
    CHECK(guess_indent(Text("/*\n * one\n * two\n */\nvoid a() {\n    b();\n}\n"), Indent{false, 2}) == Indent{false, 4});
}
