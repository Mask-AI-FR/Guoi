#include "lsp/passages_view.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <string>

using namespace guoi;
using namespace guoi::lsp;

namespace {

using Kind = Passage::Kind;
using Look = Piece::Look;

const syntax::Language& python() { return syntax::language_by_id("python"); }

std::string words_of(const Passage& passage) {
    std::string out;
    for (const auto& line : passage.lines) {
        if (!out.empty()) out += "\n";
        for (const Piece& piece : line) out += piece.words;
    }
    return out;
}

bool has(const Passage& passage, const std::string& words, Look look) {
    return std::any_of(passage.lines.begin(), passage.lines.end(), [&](const auto& line) {
        return std::any_of(line.begin(), line.end(), [&](const Piece& piece) { return piece.words == words && piece.look == look; });
    });
}

} // namespace

TEST_CASE("an explanation becomes code, words, lines and lists") {
    const auto passages = read_passages("```python\n(function) def price(count: int) -> int\n```\n---\nWhat it costs,\nwith **tax**.\n\n* `count`: how many\n* *tax*: in cents\n    1. or not\n", python());
    REQUIRE(passages.size() == 6);
    CHECK(passages[0].kind == Kind::code);
    CHECK(words_of(passages[0]) == "(function) def price(count: int) -> int");
    CHECK(passages[1].kind == Kind::line);
    CHECK(passages[2].kind == Kind::text);
    CHECK(words_of(passages[2]) == "What it costs, with tax.");
    CHECK(has(passages[2], "tax", Look::strong));
    CHECK((passages[3].kind == Kind::item && passages[3].mark == "•" && passages[3].depth == 0));
    CHECK(has(passages[3], "count", Look::code));
    CHECK(has(passages[4], "tax", Look::emphasis));
    CHECK((passages[5].mark == "1." && passages[5].depth == 1));
}

TEST_CASE("code in an explanation gets the colours of its language, however it is called") {
    const auto keyword_in = [](const std::string& markdown) {
        const auto passages = read_passages(markdown, python());
        REQUIRE(passages.size() == 1);
        const auto& line = passages.front().lines.front();
        return std::any_of(line.begin(), line.end(), [](const Piece& piece) { return piece.kind == syntax::Kind::keyword; });
    };
    CHECK(keyword_in("```\nreturn 1\n```")); // the language of the file
    CHECK(keyword_in("```ts\nconst a = 1\n```"));
    CHECK(keyword_in("```TypeScript\nconst a = 1\n```"));
    CHECK(keyword_in("```python3\nreturn 1\n```"));
    CHECK(keyword_in("```rust,ignore\nlet a = 1;\n```"));
    CHECK_FALSE(keyword_in("```text\nreturn 1\n```"));
}

TEST_CASE("links and tags leave only their words, pictures nothing") {
    const auto passages = read_passages("See [the guide](https://example.com \"x\") and <b>more</b>. ![logo](data:image/png;base64,AAAA)\n\n<p>Plain\nwords</p>\n\n[a]: https://example.com\n", python());
    REQUIRE(passages.size() == 2);
    CHECK(words_of(passages[0]) == "See the guide and more.");
    CHECK(words_of(passages[1]) == "Plain words");
    CHECK(read_passages("![logo](https://example.com/a.png)", python()).empty());
    CHECK(read_passages("", python()).empty());
    CHECK(read_passages("---\n\n---", python()).empty());
}

TEST_CASE("a table keeps its rows, and a cell in it may be empty") {
    const auto passages = read_passages("| | price |\n|---|---|\n| bread | 3 |\n| | |\n", python());
    REQUIRE(passages.size() == 1);
    CHECK(words_of(passages[0]) == "price\nbread   3");
    CHECK(has(passages[0], "price", Look::strong));
}

TEST_CASE("signs that mean something only in some notebooks are shown as they are") {
    const auto passages = read_passages("Costs $5 and $6, see [[x]] and #price, snake_case_name \\*args :smile:", python());
    REQUIRE(passages.size() == 1);
    CHECK(words_of(passages[0]) == "Costs $5 and $6, see [[x]] and #price, snake_case_name *args :smile:");
}

TEST_CASE("lines that belong apart stay apart, and tabs become spaces") {
    CHECK(words_of(read_passages("one  \ntwo\\\nthree", python()).front()) == "one\ntwo\nthree");
    CHECK(words_of(read_passages("```\n\n\tif x:\n\t\treturn\n\n```", python()).front()) == "    if x:\n        return");
}

TEST_CASE("clangd's line of code comes first, and what it says is not said twice") {
    const syntax::Language& cpp = syntax::language_by_id("cpp");
    const auto method = read_passages("### instance-method `cost`\n\n---\n→ `int`\n\nParameters:\n\n- `int extra`\n\nPrice of this line, in cents.  \n\\\\param extra what comes on top\n\n---\n```cpp\n// In Item\npublic: int cost(int extra) const\n```", cpp);
    REQUIRE(method.size() == 4);
    CHECK((method[0].kind == Kind::code && words_of(method[0]) == "// In Item\npublic: int cost(int extra) const"));
    CHECK(method[1].kind == Kind::line);
    CHECK(words_of(method[2]) == "Price of this line, in cents.");
    CHECK((method[3].kind == Kind::item && words_of(method[3]) == "extra what comes on top"));
    // Only the words know what "auto" is.
    const auto variable = read_passages("### variable `first`\n\n---\nType: `const Item &`\n\nValue = `0`\n\n---\n```cpp\nconst auto &first = 10\n```", cpp);
    REQUIRE(variable.size() == 4);
    CHECK(words_of(variable[2]) == "Type: const Item &");
    CHECK(words_of(variable[3]) == "Value = 0"); // 10 is another number
    const auto lambda = read_passages("### variable `add`\n\n---\n→ `void`\n\nParameters:\n\n- `int more`\n- `Item &item`\n\n---\n```cpp\nauto add = [&](int more) {}\n```", cpp);
    REQUIRE(lambda.size() == 5);
    CHECK(words_of(lambda[3]) == "Parameters:");
    CHECK(words_of(lambda[4]) == "Item &item");
    CHECK(read_passages("### struct `Item`\n\n---\n```cpp\nstruct Item {}\n```", cpp).size() == 1);
}

TEST_CASE("an example at the end of an explanation stays there") {
    const auto example = read_passages("## Title\n\nWords\n\n```python\na = 1\n```", python());
    REQUIRE(example.size() == 3);
    CHECK(example[2].kind == Kind::code);
    const auto apart = read_passages("Words\n\n---\n```python\na = 1\n```", python());
    REQUIRE(apart.size() == 3);
    CHECK(apart[0].kind == Kind::text);
}

TEST_CASE("an explanation without end is cut and takes no time") {
    std::string much;
    for (int i = 0; i < 40000; ++i) much += "* item **" + std::to_string(i) + "** [x](y)\n\n";
    const auto start = std::chrono::steady_clock::now();
    CHECK(read_passages(much, python()).size() <= 201);
    const auto deep = read_passages(std::string(20000, '>') + " x", python());
    const auto open = read_passages(std::string(50000, '[') + std::string(50000, '*'), python());
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
    std::string code = "```python\n";
    for (int i = 0; i < 2000; ++i) code += "a = 1\n";
    CHECK(read_passages(code, python()).front().lines.size() == 61);
}

TEST_CASE("eighty letters of code fit in a card, and the rest of a longer line stays below its beginning") {
    const std::string fits(76, 'a');
    const std::string longer(120, 'b');
    Explained explained;
    explained.passages = read_passages("```python\nif order:\n    " + fits + "\n    " + longer + "\n```", python());
    test::Stage stage([&](bamboo::Ui& ui) { return bamboo::div().w(bamboo::px(width_of(explained))).child(draw_explained(ui, explained)); });
    if (!stage.works()) return;
    const bamboo::Rect first = stage.place_of("if order:");
    CHECK(stage.place_of(fits).x > first.x + 20);
    CHECK(stage.place_of(fits).h == doctest::Approx(first.h));
    CHECK(stage.place_of(longer).x == doctest::Approx(stage.place_of(fits).x));
    CHECK(stage.place_of(longer).h == doctest::Approx(2 * first.h));
}

// Two names of a project can look the same and be different: here is what parts them.
TEST_CASE("a sign that nobody can see has a picture in explanations and arguments") {
    const auto passages = read_passages("```python\nis_\u200Badmin = True\n```\nOnly for\u202E **chiefs\u2066**, `x\u200B`", python());
    REQUIRE(passages.size() == 2);
    CHECK(words_of(passages[0]) == "is_\uFFFDadmin = True");
    CHECK(words_of(passages[1]) == "Only for\uFFFD chiefs\uFFFD, x\uFFFD");

    Arguments call;
    call.signature.label = "pay(to\u202E: str, much: int)";
    call.signature.from = 4;
    call.signature.to = static_cast<int>(call.signature.label.find(','));
    test::Stage stage([&](bamboo::Ui& ui) { return bamboo::div().w(bamboo::px(width_of(call))).child(draw_arguments(ui, call)); });
    if (!stage.works()) return;
    CHECK(stage.shows("pay(to\uFFFD: str, much: int)"));
}

TEST_CASE("a card is wide enough for the pictures in a problem") {
    test::Stage stage([](bamboo::Ui&) { return bamboo::div(); });
    if (!stage.works()) return;
    const auto wide = [](const std::string& message) {
        Explained explained;
        explained.problems.push_back({.message = message});
        return width_of(explained);
    };
    CHECK(wide("bread\u200B\u200B\u200B\u200B is not known here") == wide("bread\uFFFD\uFFFD\uFFFD\uFFFD is not known here"));
}

TEST_CASE("long sentences keep a card as narrow as is good to read") {
    std::string much;
    for (int i = 0; i < 60; ++i) much += "a word and another one ";
    Explained explained;
    explained.passages = read_passages(much, python());
    float width = 0;
    test::Stage stage([&](bamboo::Ui& ui) {
        width = width_of(explained);
        return draw_explained(ui, explained);
    });
    if (!stage.works()) return;
    stage.draw();
    CHECK(width == doctest::Approx(520));
}
