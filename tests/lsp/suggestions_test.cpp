#include "lsp/suggestions.hpp"

#include "complete/list_view.hpp"

#include <doctest/doctest.h>

#include <memory>
#include <string>

using namespace guoi;
using namespace guoi::lsp;
using complete::ItemKind;

namespace {

const syntax::Language& kPlain = syntax::plain_text();

Conversation::Params answer(std::string_view text) {
    auto out = json::parse(text);
    REQUIRE(out.has_value());
    return std::make_shared<const json::Value>(std::move(*out));
}

} // namespace

TEST_CASE("a suggestion is read with all it brings") {
    Places places(text::Text("import a\nthing.co"), Units::utf16);
    const auto read = read_suggestions(answer(R"j({"isIncomplete":true,"items":[{
        "label":"cost","kind":2,"detail":"func() int\nmore","documentation":{"kind":"markdown","value":"Price of **this** line."},
        "sortText":"0001","filterText":"cost","preselect":true,"tags":[1],"insertTextFormat":2,
        "textEdit":{"range":{"start":{"line":1,"character":6},"end":{"line":1,"character":8}},"newText":"cost($1)"},
        "additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"import b\n"}],
        "command":{"title":"","command":"editor.action.triggerSuggest"},"data":{"id":7}}]})j"), places, kPlain);
    CHECK(read.partial);
    REQUIRE(read.items.size() == 1);
    const complete::Item& item = read.items[0];
    CHECK(item.label == "cost");
    CHECK(item.kind == ItemKind::method);
    CHECK(item.detail == "int");
    CHECK(item.signature == "func() int");
    CHECK(item.about == "Price of **this** line.");
    CHECK(item.insert == "cost($1)");
    CHECK(item.snippet);
    CHECK(item.preferred);
    CHECK(item.outdated);
    CHECK(item.again);
    CHECK(item.replaces == text::Range{{1, 6}, {1, 8}});
    REQUIRE(item.also.size() == 1);
    CHECK(item.also[0].second == "import b\n");
    REQUIRE(item.origin);
    CHECK((*static_cast<const json::Value*>(item.origin.get()))["data"]["id"].as_int() == 7);
}

TEST_CASE("values that are the same for all are said once by the server") {
    Places places(text::Text("ab"), Units::utf16);
    const auto read = read_suggestions(answer(R"({"itemDefaults":{"insertTextFormat":2,"editRange":{"insert":{"start":{"line":0,"character":0},"end":{"line":0,"character":2}},
        "replace":{"start":{"line":0,"character":0},"end":{"line":0,"character":2}}}},"items":[{"label":"abc","textEditText":"abc$0"},{"label":"abd","insertTextFormat":1}]})"), places, kPlain);
    REQUIRE(read.items.size() == 2);
    CHECK(read.items[0].insert == "abc$0");
    CHECK(read.items[0].snippet);
    CHECK(read.items[0].replaces == text::Range{{0, 0}, {0, 2}});
    CHECK(read.items[1].insert == "abd");
    CHECK_FALSE(read.items[1].snippet);
}

TEST_CASE("signs that other editors want before a name are taken away") {
    Places places(text::Text(""), Units::utf16);
    const auto read = read_suggestions(answer(R"j([{"label":" printf(const char *, ...)","filterText":"printf","insertText":"printf"},{"label":"•puts"}])j"), places, kPlain);
    REQUIRE(read.items.size() == 2);
    CHECK(read.items[0].label == "printf(const char *, ...)");
    CHECK(read.items[1].label == "puts");
}

TEST_CASE("nonsense gives no suggestions, and empty edits write nothing by accident") {
    Places places(text::Text("a"), Units::utf16);
    CHECK(read_suggestions(answer("null"), places, kPlain).items.empty());
    CHECK(read_suggestions(answer(R"({"items":"many"})"), places, kPlain).items.empty());
    const auto odd = read_suggestions(answer(R"([{"label":""},5,{"kind":3},{"label":"x","kind":999,"sortText":4,"textEdit":7}])"), places, kPlain);
    REQUIRE(odd.items.size() == 1);
    CHECK(odd.items[0].insert == "x");
    CHECK(odd.items[0].kind == ItemKind::other);
}

TEST_CASE("arguments that are told apart from the type are said when there is no help text") {
    Places places(text::Text("a"), Units::utf16);
    const auto read = read_suggestions(answer(R"j([{"label":"reserve","kind":2,"detail":"void","labelDetails":{"detail":"(size_type n)"}},
        {"label":"push_back","kind":2,"detail":"[2 overloads]","labelDetails":{"detail":"(…)"}},
        {"label":"HashMap","kind":7,"labelDetails":{"detail":"(use std::collections::HashMap)"}}])j"), places, kPlain);
    REQUIRE(read.items.size() == 3);
    CHECK(read.items[0].detail == "void");
    CHECK(read.items[0].signature == "reserve(size_type n)");
    CHECK(read.items[1].detail == "2 overloads");
    CHECK(read.items[1].signature == "push_back(…)");
    CHECK(read.items[2].signature.empty());
}

TEST_CASE("a type that is told only in front of the help text is found there") {
    Places places(text::Text("a"), Units::utf16);
    complete::Item item;
    item.label = "cost";
    const auto full = with_details(item, *answer(R"({"label":"cost","documentation":{"kind":"markdown","value":"```python\ndef cost() -> int\n```\n---\nPrice of this line, in cents."}})"), places, kPlain);
    CHECK(full.detail == "int");
    CHECK(full.signature == "def cost() -> int");
    CHECK(complete::first_line(full.about) == "Price of this line, in cents.");
}

TEST_CASE("the commands of a C++ comment are not read out in the list") {
    Places places(text::Text("a"), Units::utf16);
    const auto read = read_suggestions(answer(R"j([{"label":"push_back","documentation":{"kind":"markdown","value":"@brief  Add data to the end of the %vector.  \n@param  __x  Data."}}])j"),
                                       places, syntax::language_by_id("cpp"));
    REQUIRE(read.items.size() == 1);
    CHECK(complete::first_line(read.items[0].about) == "Add data to the end of the vector.");
}

TEST_CASE("what the server finds out later is added, what it leaves out stays") {
    Places places(text::Text("a"), Units::utf16);
    complete::Item item;
    item.label = "path";
    item.detail = "os";
    const auto full = with_details(item, *answer(R"({"label":"path","documentation":"Joins","additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"import os\n"}]})"), places, kPlain);
    CHECK(full.about == "Joins");
    CHECK(full.detail == "os");
    CHECK(full.also.size() == 1);
}
