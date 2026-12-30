#include "json/json.hpp"

#include <doctest/doctest.h>

using namespace guoi::json;

TEST_CASE("values survive a round trip in their order") {
    const std::string text = R"({"b":1,"a":[true,null,-2.5,"é\n\"q\""],"big":9007199254740993})";
    const auto value = parse(text);
    REQUIRE(value);
    CHECK(dump(*value) == text);
    CHECK((*value)["a"].items()[2].as_number() == -2.5);
    CHECK((*value)["big"].as_int() == 9007199254740993);
}

TEST_CASE("a whole number too big for 64 bits stays nearly the same") {
    const auto value = parse(R"([18446744073709551615,-9223372036854775809,9223372036854775807])");
    REQUIRE(value);
    CHECK(value->items()[0].as_number() == 18446744073709551615.0);
    CHECK(value->items()[1].as_number() == -9223372036854775809.0);
    CHECK(value->items()[2].as_int() == 9223372036854775807);
    CHECK(value->items()[0].as_int(7) == 7); // no whole number of ours can hold it
}

TEST_CASE("signs that are no number") {
    for (const char* text : {"-", "+5", ".", "1.2.3", "1e", "--1", "1-2"}) {
        CAPTURE(text);
        CHECK_FALSE(parse(text));
    }
}

TEST_CASE("missing things read as empty") {
    const Value value = Value::object({{"a", 1}});
    CHECK(value["x"]["y"].is_null());
    CHECK(value["a"].as_string().empty());
    CHECK(value["x"].items().empty());
    CHECK(value["x"].as_int(7) == 7);
}

TEST_CASE("comments and a last comma are fine") {
    const auto value = parse("{\n // why\n \"a\": 1, /* b */ \"c\": [1, 2,],\n}");
    REQUIRE(value);
    CHECK((*value)["c"].items().size() == 2);
}

TEST_CASE("wrong JSON says where") {
    ParseError error;
    CHECK_FALSE(parse(R"({"a": tru})", &error));
    CHECK(error.at == 6);
    CHECK_FALSE(parse("[1 2]"));
    CHECK_FALSE(parse("\"open"));
    CHECK_FALSE(parse("{} x"));
    CHECK_FALSE(parse(""));
    CHECK_FALSE(parse(std::string(100000, '[')));
}

TEST_CASE("escaped characters") {
    CHECK(parse(R"("\u00e9\ud83d\ude00\/")")->as_string() == "é😀/");
    CHECK(parse(R"("\ud83d")")->as_string() == "\xEF\xBF\xBD");
    CHECK(dump(Value(std::string("\x01", 1))) == "\"\\u0001\"");
}

TEST_CASE("setting keeps the place of a member") {
    Value value = *parse(R"({"a":1,"b":2})");
    value.set("a", 3);
    value.set("c", "x");
    CHECK(dump(value) == R"({"a":3,"b":2,"c":"x"})");
    CHECK(dump(value, 2) == "{\n  \"a\": 3,\n  \"b\": 2,\n  \"c\": \"x\"\n}");
}
