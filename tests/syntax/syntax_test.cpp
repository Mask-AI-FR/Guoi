#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

#include <random>
#include <string>

using namespace guoi;
using syntax::Kind;
using test::Coloured;
using File = test::OpenFile;

namespace {

constexpr std::string_view kPython = R"(from dataclasses import dataclass

@dataclass
class Item:
    price: int  # in cents
    quantity: int = 1

    def cost(self) -> int:
        """Price of this line."""
        return self.price * self.quantity

def receipt(order: list[Item]) -> str:
    return "\n".join(f"{item.price} é" for item in order)
)";

constexpr std::string_view kPage = R"(<!doctype html>
<style>
  .shop { color: #333; }
</style>
<body class="shop">
  <h1>Café &amp; bread</h1>
  <script>
    const price = 3; // in cents
    function add(item) { return `${item.name} é`; }
  </script>
</body>
)";

} // namespace

TEST_CASE("Python looks as in the drawing") {
    File file("python", kPython);
    platform::settle();
    CHECK(file.news > 0);
    CHECK(file.kind(0, "from") == Kind::keyword);
    CHECK(file.kind(0, "dataclasses") == Kind::variable);
    CHECK(file.kind(2, "@") == Kind::decorator);
    CHECK(file.kind(2, "dataclass") == Kind::decorator);
    CHECK(file.kind(3, "class") == Kind::keyword);
    CHECK(file.kind(3, "Item") == Kind::type);
    CHECK(file.kind(4, "price") == Kind::variable);
    CHECK(file.kind(4, "int") == Kind::type);
    CHECK(file.kind(4, "# in") == Kind::comment);
    CHECK(file.kind(5, "1") == Kind::number);
    CHECK(file.kind(7, "cost") == Kind::function);
    CHECK(file.kind(8, "Price") == Kind::string);
    CHECK(file.kind(11, "list") == Kind::type);
    CHECK(file.kind(12, "join") == Kind::function);
    CHECK(file.kind(12, " in ") == Kind::plain);
    CHECK(file.kind(12, "in order") == Kind::keyword);
}

TEST_CASE("colours stay next to their words before the parser is asked") {
    File file("python", "x = 1\ny = 'a'  # note\n");
    platform::settle();
    REQUIRE(file.kind(1, "'a'") == Kind::string);
    file.edit(0, 0, "\n\n");
    CHECK(file.kind(3, "'a'") == Kind::string);
    CHECK(file.kind(3, "# note") == Kind::comment);
    file.edit(file.text.line_start(3), 0, "long_");
    CHECK(file.kind(3, "'a'") == Kind::string);
    // Typing at the end of a comment goes on in the colour of the comment.
    file.edit(file.text.line_end(3), 0, "s");
    CHECK(file.kind(3, "s") == Kind::comment);
    // A line cut in two keeps the colours of both halves.
    file.edit(file.text.line_start(3) + 9, 0, "\n");
    CHECK(file.kind(4, "'a'") == Kind::string);
    CHECK(file.kind(4, "# note") == Kind::comment);
    platform::settle();
    CHECK(file.kind(4, "'a'") == Kind::string);
}

TEST_CASE("after any edits the colours are those of a file opened fresh") {
    struct Case {
        std::string_view language;
        std::string_view start;
        std::vector<std::string> pieces;
    };
    const std::vector<Case> cases{
        {"python", kPython, {"x", " ", "\n", "'", "\"\"\"", "#", "(", ")", "def f(a):\n    return a\n", "é", "1", "class A:\n"}},
        {"html", kPage, {"x", " ", "\n", "'", "\"", "<", ">", "</script>", "<script>", "/*", "*/", "é", "<style>b { c: 1px }</style>\n", "{", "}"}},
    };
    std::mt19937 random(7);
    const auto below = [&](std::size_t end) { return std::uniform_int_distribution<std::size_t>(0, end)(random); };
    for (int round = 0; round < 40; ++round) {
        const Case& now = cases[static_cast<std::size_t>(round) % cases.size()];
        File file(now.language, now.start);
        if (round % 4 < 2) platform::settle();
        for (int i = 0; i < 15; ++i) {
            const std::size_t at = file.text.line_start(static_cast<int>(below(static_cast<std::size_t>(file.text.line_count())))) + below(3);
            // Whole letters only: the editor never cuts one in two.
            const std::size_t from = file.text.offset(file.text.position(at));
            const bool ascii = file.text.slice(from, from + 6).find('\xC3') == std::string::npos;
            file.edit(from, ascii ? below(5) : 0, now.pieces[below(now.pieces.size() - 1)]);
            if (i % 4 == 0) platform::settle();
        }
        const Coloured live = file.all();
        CAPTURE(round);
        CAPTURE(file.text.str());
        CHECK(test::first_difference(live, syntax::colour(file.colours.language(), file.text)) == "");
    }
}

TEST_CASE("a language without a parser gets simple colours") {
    File file("bat", "rem a note\nset name=\"x\"\nif exist a goto end\n");
    platform::settle();
    CHECK(file.kind(1, "set") == Kind::keyword);
    CHECK(file.kind(1, "\"x\"") == Kind::string);
    CHECK(file.kind(2, "if") == Kind::keyword);
    File plain("plaintext", "if this is 1 \"text\" it stays plain\n");
    platform::settle();
    CHECK(plain.colours.line(0).empty());
}

TEST_CASE("simple colours know big letters, words with a sign or a dash, and apostrophes") {
    File batch("bat", "REM a note\nIF EXIST a GOTO end\n");
    platform::settle();
    CHECK(batch.kind(0, "note") == Kind::comment);
    CHECK(batch.kind(1, "GOTO") == Kind::keyword);
    File books("bibtex", "@article{shop,\n  title = {An article}\n");
    platform::settle();
    CHECK(books.kind(0, "@article") == Kind::keyword);
    CHECK(books.kind(1, "article") == Kind::plain);
    File counter("vhdl", "if clock'event and clock = '1' then\n");
    platform::settle();
    CHECK(counter.kind(0, "event") == Kind::plain);
    CHECK(counter.kind(0, "and") == Kind::keyword);
    CHECK(counter.kind(0, "'1'") == Kind::string);
    File drawing("d2", "a: { style.stroke-width: 2; label-near: b }\n");
    platform::settle();
    CHECK(drawing.kind(0, "stroke-width") == Kind::keyword);
    CHECK(drawing.kind(0, "-width") == Kind::keyword);
    CHECK(drawing.kind(0, "label-near") == Kind::plain);
}

TEST_CASE("files open and close quickly, also in the middle of the work") {
    std::string big;
    for (int i = 0; i < 300; ++i) big += kPython;
    for (int i = 0; i < 200; ++i) {
        File file(i % 2 == 0 ? "python" : "javascript", big);
        file.edit(10, 3, "abc\n");
        if (i % 20 == 0) platform::run_window_tasks();
    }
    platform::settle();
}

TEST_CASE("an empty file and a file that becomes empty") {
    File file("python", "");
    platform::settle();
    CHECK(file.colours.line(0).empty());
    CHECK(file.colours.line(-1).empty());
    CHECK(file.colours.line(5).empty());
    file.edit(0, 0, "import a");
    platform::settle();
    CHECK(file.kind(0, "import") == Kind::keyword);
    file.edit(0, file.text.size(), "");
    platform::settle();
    CHECK(file.colours.line(0).empty());
}

TEST_CASE("a line of a million signs stays plain and holds nothing up") {
    std::string text = "a = 1\nb = [";
    for (int i = 0; i < 200'000; ++i) text += "1234,";
    File file("python", text + "]\nc = 2\n");
    platform::settle();
    CHECK(file.kind(0, "1") == Kind::number);
    CHECK(file.colours.line(1).empty());
    CHECK(file.kind(2, "2") == Kind::number);
}
