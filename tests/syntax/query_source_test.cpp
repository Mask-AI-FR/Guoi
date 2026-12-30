#include "syntax/query_source.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace guoi::syntax;

namespace {

std::string checked(std::string_view source) {
    return with_groups_checked(source, [](std::string_view name) { return name == "type" || name == "value"; });
}

} // namespace

TEST_CASE("a file with questions is cut into its pieces") {
    const std::string source = "; (not this)\n(a (b) @c)+ @d\n[\"if\" \"(\"] @keyword ; why\n\"x\" @y";
    std::string pieces;
    for (const auto& [from, to] : patterns_of(source)) pieces += source.substr(from, to - from) + "|";
    CHECK(pieces == "(a (b) @c)+ @d|[\"if\" \"(\"] @keyword|\"x\" @y|");
    const auto second = pattern_around(source, source.find("@keyword"));
    REQUIRE(second);
    CHECK(source.substr(second->first, 5) == "[\"if\"");
    CHECK_FALSE(pattern_around(source, source.size()));
}

TEST_CASE("a name for a group of nodes is looked at, also when it comes first") {
    CHECK(checked("(type (name) @type)") == "(_ (type (name) @type))");
    CHECK(checked("; types\n(type (name) @type) @all\n(name) @a") == "; types\n(_ (type (name) @type) @all)\n(name) @a");
    CHECK(checked("((type (name) @a) (#eq? @a \"x)\"))") == "((_ (type (name) @a)) (#eq? @a \"x)\"))");
    CHECK(checked("(value\n  \"(\" ; not )\n  (name))? @b") == "(_ (value\n  \"(\" ; not )\n  (name))? @b)");
}

TEST_CASE("everything else in a file with questions stays as it is") {
    for (const char* same : {"", "(type) @type", "(type/name (part)) @a", "(name (type (name) @a))", "[(type (name)) (name)] @a", "(types (name)) @a",
                             "\"(type (name))\" @a", "(type", "((type", "("}) {
        CAPTURE(same);
        CHECK(checked(same) == same);
    }
    // Half a pattern at the end of a file is closed where the file ends.
    CHECK(checked("(type (name") == "(_ (type (name)");
}
