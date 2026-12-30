#include "settings/member_text.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;
using settings::with_value;
using settings::without_value;

TEST_CASE("changing a value leaves comments, order and unknown values alone") {
    const std::string before = R"({
  // I like it dark
  "theme": "dark", // at night
  "mine": { "a": [1, 2, "}"] },

  "code_size": 13
}
)";
    const std::string after = R"({
  // I like it dark
  "theme": "light", // at night
  "mine": { "a": [1, 2, "}"] },

  "code_size": 13
}
)";
    CHECK(with_value(before, {"theme"}, "light") == after);
}

TEST_CASE("a new value goes to the end, and a comment stays on its line") {
    CHECK(with_value("{\n  \"a\": 1 // one\n}\n", {"b"}, 2) == "{\n  \"a\": 1, // one\n  \"b\": 2\n}\n");
    CHECK(with_value("{\n    \"a\": 1,\n}\n", {"b"}, true) == "{\n    \"a\": 1,\n    \"b\": true\n}\n");
    CHECK(with_value("{\"a\": 1}", {"b"}, 2) == "{\"a\": 1,\n\"b\": 2\n}");
    CHECK(with_value("{}", {"b"}, 2) == "{\n  \"b\": 2\n}");
    CHECK(with_value("{\n  // only words\n}\n", {"b"}, 2) == "{\n  // only words\n  \"b\": 2\n}\n");
}

TEST_CASE("a value inside another one can be added, changed and taken out") {
    std::string text = "{\n  \"theme\": \"dark\"\n}\n";
    text = with_value(text, {"shortcuts", "file.save"}, "Ctrl+S");
    CHECK(text == "{\n  \"theme\": \"dark\",\n  \"shortcuts\": {\n    \"file.save\": \"Ctrl+S\"\n  }\n}\n");
    text = with_value(text, {"shortcuts", "file.open"}, "Ctrl+O");
    CHECK(text == "{\n  \"theme\": \"dark\",\n  \"shortcuts\": {\n    \"file.save\": \"Ctrl+S\",\n    \"file.open\": \"Ctrl+O\"\n  }\n}\n");
    text = without_value(text, {"shortcuts", "file.open"});
    CHECK(text == "{\n  \"theme\": \"dark\",\n  \"shortcuts\": {\n    \"file.save\": \"Ctrl+S\"\n  }\n}\n");
    CHECK(without_value(text, {"shortcuts", "nothing"}) == text);
    CHECK(without_value(text, {"nothing", "at all"}) == text);
}

TEST_CASE("signs inside words and comments do not end a value") {
    const std::string before = R"({ "a": "x \" } , //", /* } , */ "b": [ "]", { "c": "}" } /* ] */ ], "d": 4 })";
    CHECK(with_value(before, {"d"}, 5) == R"({ "a": "x \" } , //", /* } , */ "b": [ "]", { "c": "}" } /* ] */ ], "d": 5 })");
    CHECK(with_value(before, {"b"}, false) == R"({ "a": "x \" } , //", /* } , */ "b": false, "d": 4 })");
}

TEST_CASE("a new value never lands inside a comment, and none is read from there") {
    CHECK(with_value("{\n  \"a\": 1 /* one\n  two */\n}\n", {"b"}, 2) == "{\n  \"a\": 1, /* one\n  two */\n  \"b\": 2\n}\n");
    CHECK(with_value("{\n  \"a\": 1 // not /* here\n}\n", {"b"}, 2) == "{\n  \"a\": 1, // not /* here\n  \"b\": 2\n}\n");
    // The star that begins a comment does not end it.
    CHECK(with_value("{ /*/ \"a\": 1, */ \"a\": 2 }", {"a"}, 3) == "{ /*/ \"a\": 1, */ \"a\": 3 }");
}

TEST_CASE("whatever is changed, the text can be read again and says the new value") {
    const std::vector<std::string> texts = {"{}", "{ }", "{\n}", "{\"a\":1}", "{\"a\":1,}", "{\n\"a\": {\"x\": 1}, // c\n}", "// top\n{\n  \"a\": 1 /* c */\n}\n// end\n",
                                            "{\n  \"a\": {\n    \"deep\": {}\n  }\n}", "{\"s\": 5}", "{\"s\": {\"t\": 1}, \"b\": 2}", "{\"s\": {\"t\": 1,}}"};
    for (const std::string& text : texts) {
        CAPTURE(text);
        REQUIRE(json::parse(text));
        for (const settings::Way& way : {settings::Way{"b"}, settings::Way{"a"}, settings::Way{"s", "t"}, settings::Way{"s", "u"}}) {
            const std::string changed = with_value(text, way, "new");
            CAPTURE(changed);
            const auto read = json::parse(changed);
            REQUIRE(read);
            const json::Value& value = way.size() == 1 ? (*read)[way[0]] : (*read)[way[0]][way[1]];
            CHECK(value.as_string() == "new");
            const std::string gone = without_value(changed, way);
            CAPTURE(gone);
            const auto read_again = json::parse(gone);
            REQUIRE(read_again);
            CHECK((way.size() == 1 ? (*read_again)[way[0]] : (*read_again)[way[0]][way[1]]).is_null());
        }
    }
}
