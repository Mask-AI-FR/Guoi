#include "lsp/answers.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;
using namespace guoi::lsp;

namespace {

json::Value value(std::string_view text) {
    const auto out = json::parse(text);
    REQUIRE(out.has_value());
    return *out;
}

Places places_of(std::string_view text) { return {text::Text(text), Units::utf16}; }

} // namespace

TEST_CASE("the explanation of a name is read in every form servers use") {
    Places places = places_of("price = 1");
    const auto hover = read_hover(value(R"j({"contents":{"kind":"markdown","value":"**price**"},"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":5}}})j"), places);
    REQUIRE(hover.has_value());
    CHECK(hover->markdown == "**price**");
    CHECK(hover->range == text::Range{{0, 0}, {0, 5}});
    CHECK(read_hover(value(R"j({"contents":"words"})j"), places)->markdown == "words");
    CHECK(read_hover(value(R"j({"contents":[{"language":"go","value":"func a()"},"does a"]})j"), places)->markdown == "```go\nfunc a()\n```\n\ndoes a");
    CHECK(read_hover(value(R"j({"contents":{"kind":"plaintext","value":"a * b\nc"}})j"), places)->markdown == "a \\* b  \nc");
    CHECK_FALSE(read_hover(value(R"j({"contents":""})j"), places).has_value());
    CHECK_FALSE(read_hover(value("null"), places).has_value());
}

TEST_CASE("the argument being typed is found by its place and by its name") {
    const auto by_place = read_signature(value(R"j({"signatures":[{"label":"é(a, b)","parameters":[{"label":[2,3]},{"label":[5,6],"documentation":"the second"}]}],"activeParameter":1})j"));
    REQUIRE(by_place.has_value());
    CHECK(by_place->label.substr(static_cast<std::size_t>(by_place->from), static_cast<std::size_t>(by_place->to - by_place->from)) == "b");
    CHECK(by_place->markdown == "the second");
    const auto by_name = read_signature(value(R"j({"signatures":[{"label":"x()"},{"label":"count(count)","documentation":"counts","parameters":[{"label":"count"}]}],"activeSignature":1})j"));
    REQUIRE(by_name.has_value());
    CHECK(by_name->from == 6);
    CHECK(by_name->to == 11);
    CHECK(by_name->number == 2);
    CHECK(by_name->count == 2);
    CHECK(by_name->markdown == "counts");
}

TEST_CASE("a call without arguments left, or none at all, is no accident") {
    const auto past = read_signature(value(R"j({"signatures":[{"label":"f(a)","parameters":[{"label":"a"}],"activeParameter":7}],"activeSignature":99})j"));
    REQUIRE(past.has_value());
    CHECK(past->from == past->to);
    CHECK_FALSE(read_signature(value(R"j({"signatures":[]})j")).has_value());
    CHECK_FALSE(read_signature(value("null")).has_value());
    CHECK_FALSE(read_signature(value(R"j({"signatures":[{"label":7}]})j")).has_value());
}

TEST_CASE("problems keep their level, their source and their code") {
    Places places = places_of("one\ntwo");
    const auto marks = read_marks(value(R"j([
        {"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":3}},"severity":2,"message":"unused","source":"vet","code":"U1000"},
        {"range":{"start":{"line":9,"character":0},"end":{"line":9,"character":3}},"message":"far away","code":2304},
        {"range":3,"message":""}, 7, {"severity":4,"message":"no place"}])j"), places, "/shop/a.go");
    REQUIRE(marks.size() == 3);
    CHECK(marks[0].level == editor::Mark::Level::warning);
    CHECK(marks[0].range == text::Range{{1, 0}, {1, 3}});
    CHECK(marks[0].source == "vet");
    CHECK(marks[0].code == "U1000");
    CHECK(marks[1].level == editor::Mark::Level::error);
    CHECK(marks[1].range == text::Range{{1, 3}, {1, 3}});
    CHECK(marks[1].code == "2304");
    CHECK(marks[2].range == text::Range{});
}

TEST_CASE("a problem names the other places it has to do with") {
    Places places = places_of("one\ntwo");
    const auto marks = read_marks(value(R"j([{"range":{},"message":"No matching function for call to 'total'","relatedInformation":[
        {"location":{"uri":"file:///shop/a.cpp","range":{"start":{"line":15,"character":4}}},"message":"Candidate function not viable"},
        {"location":{"uri":"file:///shop/order.hpp","range":{"start":{"line":2,"character":0}}},"message":"Declared here"},
        {"message":""}, 7]}])j"), places, "/shop/a.cpp");
    REQUIRE(marks.size() == 1);
    CHECK(marks[0].message == "No matching function for call to 'total'\nLine 16: Candidate function not viable\norder.hpp, line 3: Declared here");
}

TEST_CASE("a repair that Guoi does not offer is not promised") {
    Places places = places_of("one");
    const auto marks = read_marks(value(R"j([{"range":{},"message":"Expected ';' after expression (fix available)"},
        {"range":{},"message":"Unused (fixes available)\n\na.cpp:1:1: note: here"}])j"), places, "/a.cpp");
    REQUIRE(marks.size() == 2);
    CHECK(marks[0].message == "Expected ';' after expression");
    CHECK(marks[1].message == "Unused\n\na.cpp:1:1: note: here");
}

TEST_CASE("words that are cut end with a whole sign") {
    CHECK(shortened("abc", 3) == "abc");
    CHECK(shortened("abcd", 3) == "abc…");
    CHECK(shortened("aé𝄞", 2) == "a…");
    CHECK(shortened("aé𝄞", 6) == "aé…");
}

TEST_CASE("edits come out in order, and two at one place are joined") {
    Places places = places_of("abc\ndef");
    const Edits edits = read_edits(value(R"j([
        {"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":1}},"newText":"D"},
        {"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"import a\n"},
        {"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"import b\n"},
        {"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":1}},"newText":"A"}])j"), places);
    CHECK(edits == Edits{{{{0, 0}, {0, 1}}, "import a\nimport b\nA"}, {{{1, 0}, {1, 1}}, "D"}});
}

TEST_CASE("edits that contradict each other are refused as a whole") {
    Places places = places_of("abcdef");
    CHECK(read_edits(value(R"j([
        {"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":4}},"newText":"x"},
        {"range":{"start":{"line":0,"character":2},"end":{"line":0,"character":5}},"newText":"y"}])j"), places).empty());
}

TEST_CASE("places are read from both forms, each once, and only for files") {
    Library library({{"/a.py", text::Text("é = 1")}});
    const auto places = read_places(value(R"j([
        {"uri":"file:///a.py","range":{"start":{"line":0,"character":0},"end":{"line":0,"character":1}}},
        {"targetUri":"file:///a.py","targetRange":{},"targetSelectionRange":{"start":{"line":0,"character":0},"end":{"line":0,"character":1}}},
        {"uri":"https://example.org","range":{}}])j"), library, Units::utf16);
    REQUIRE(places.size() == 1);
    CHECK(places[0].path == "/a.py");
    CHECK(places[0].range == text::Range{{0, 0}, {0, 2}});
    CHECK(read_places(value(R"j({"uri":"file:///a.py","range":{}})j"), library, Units::utf16).size() == 1);
    CHECK(read_places(value("null"), library, Units::utf16).empty());
}

TEST_CASE("changes in several files are read whole or not at all") {
    Library library({{"/a.py", text::Text("one")}, {"/b.py", text::Text("one")}});
    const char* edit = R"([{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":3}},"newText":"two"}])";
    const auto old_form = read_file_edits(value(std::string(R"({"changes":{"file:///a.py":)") + edit + R"(,"file:///b.py":)" + edit + "}}"), library, Units::utf16);
    REQUIRE(old_form.has_value());
    CHECK(old_form->size() == 2);
    const std::string file = std::string(R"({"textDocument":{"uri":"file:///a.py","version":1},"edits":)") + edit + "}";
    const auto new_form = read_file_edits(value(R"({"documentChanges":[)" + file + "]}"), library, Units::utf16);
    REQUIRE(new_form.has_value());
    CHECK(new_form->front().edits.front().second == "two");
    // One of them would delete a file.
    CHECK_FALSE(read_file_edits(value(R"({"documentChanges":[)" + file + R"(,{"kind":"delete","uri":"file:///b.py"}]})"), library, Units::utf16).has_value());
    CHECK(read_file_edits(value("null"), library, Units::utf16)->empty());
}
