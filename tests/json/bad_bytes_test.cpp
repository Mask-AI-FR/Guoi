#include "json/json.hpp"
#include "support/bad_bytes.hpp"

#include <doctest/doctest.h>

#include <optional>

using namespace guoi;

TEST_CASE("spoiled JSON is refused, or means the same when it was written again") {
    const test::BadBytes from{
        .examples = {R"({"a": [1, 2.5e3, -0, "x\u00e9\ud83d\ude00\n", true, false, null], "b": {"c": {}}, "a": 2})",
                     R"(["\u0000", "\\", "\/", 1E+2, 123456789012345678901234567890] // the end)", "\"\"", "0"},
        .pieces = {"[", "{\"a\":", "\"", "\\", "\\u", "\\ud800", "\\udc00", "\\uD83D\\uDE00", "e+", "-", "nan", "true", "null", "}", "]", ",", "/*", "*/"},
        .rounds = 4000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        json::ParseError error;
        const std::optional<json::Value> value = json::parse(bytes, &error);
        if (!value) {
            CHECK_FALSE(error.reason.empty());
            CHECK(error.at <= bytes.size());
            return;
        }
        const std::optional<json::Value> again = json::parse(json::dump(*value, 2));
        REQUIRE(again);
        CHECK(json::dump(*again) == json::dump(*value));
    });
}

TEST_CASE("the place of a mistake is in the text, also when it ends too early") {
    json::ParseError error;
    CHECK_FALSE(json::parse("\"\\", &error));
    CHECK(error.at == 2);
}
