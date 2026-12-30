#include "syntax/pattern.hpp"

#include <doctest/doctest.h>

#include <string>

using guoi::syntax::Pattern;

namespace {

bool regular(std::string_view pattern, std::string_view text) {
    const auto read = Pattern::regular(pattern);
    REQUIRE(read);
    return read->fits(text);
}

bool lua(std::string_view pattern, std::string_view text) {
    const auto read = Pattern::lua(pattern);
    REQUIRE(read);
    return read->fits(text);
}

} // namespace

TEST_CASE("names are told apart by how they are written") {
    CHECK(regular("^[A-Z]", "Item"));
    CHECK_FALSE(regular("^[A-Z]", "item"));
    CHECK(regular("^[A-Z][A-Z\\d_]*$", "MAX_2"));
    CHECK_FALSE(regular("^[A-Z][A-Z\\d_]*$", "Max"));
    CHECK(regular("^(int|str|float)$", "str"));
    CHECK_FALSE(regular("^(int|str|float)$", "string"));
    CHECK(regular("", "anything"));
}

TEST_CASE("everything a pattern can be made of") {
    CHECK(regular("a{2,3}$", "caaa"));
    CHECK_FALSE(regular("^a{2,3}$", "a"));
    CHECK_FALSE(regular("^a{2}?$", ""));
    CHECK(regular("^x{2}[A-Z].+$", "xxAb"));
    CHECK(regular("(?i)^(cl:)?let\\*$", "CL:LET*"));
    CHECK(regular("\\bfor\\b", "wait for it"));
    CHECK_FALSE(regular("\\bfor\\b", "before"));
    CHECK(regular("^[^\\]a-c-]+$", "xyz"));
    CHECK_FALSE(regular("^[^\\]a-c-]+$", "x-z"));
    CHECK(regular("^(a|b)*?c", "ababc"));
    CHECK(regular("{", "a{b"));
    CHECK(regular("^é+$", "éé"));
}

TEST_CASE("Lua patterns") {
    CHECK(lua("^[%u@][%u%d_]+$", "MAX_2"));
    CHECK(lua("^on[a-z]+$", "onclick"));
    CHECK_FALSE(lua("^on[a-z]+$", "onClick"));
    CHECK(lua("^[-][-](%s?)@", "-- @param"));
    CHECK(lua("%${", "a${b}"));
    CHECK(lua("%slang%s*=", "<script lang = 'ts'>"));
    CHECK_FALSE(lua("^///[^/]", "////"));
}

TEST_CASE("what is not understood is refused, and nothing runs for ever") {
    CHECK_FALSE(Pattern::regular("(?=a)b"));
    CHECK_FALSE(Pattern::regular("(a"));
    CHECK_FALSE(Pattern::regular("[a"));
    CHECK_FALSE(Pattern::regular("\\"));
    CHECK_FALSE(Pattern::regular("((((a{999}){999}){999}){999})"));
    CHECK_FALSE(Pattern::lua("%b()"));
    CHECK_FALSE(regular("^(a+)+$", std::string(20'000, 'a') + "b"));
}
