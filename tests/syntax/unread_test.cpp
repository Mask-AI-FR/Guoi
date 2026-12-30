// What a parser cannot read still looks like code.
#include "syntax/open_file.hpp"
#include "syntax/reader.hpp"
#include "syntax/unread.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

namespace {

// The words of the places without a use for the parser, one after the other.
std::string unread_words(std::string_view language, std::string_view source, std::size_t from, std::size_t to) {
    const text::Text text(source);
    syntax::Reader reader(syntax::language_by_id(language));
    REQUIRE(reader.read(text));
    const syntax::Tree tree = reader.tree();
    std::string out;
    std::size_t before = 0;
    for (const syntax::Unread& place : syntax::unread(ts_tree_root_node(tree.get()), from, to)) {
        CHECK(place.from >= before);
        CHECK(place.from < place.to);
        CHECK(place.to <= source.size());
        before = place.is_one_piece ? place.from : place.to;
        out += "[" + text.slice(place.from, place.to) + "]";
    }
    return out;
}

} // namespace

TEST_CASE("a dialect the parser does not know keeps its texts, numbers and keywords") {
    File psql("sql", "\\echo 'Orders'\nDO $$\nBEGIN\n  IF NOT EXISTS (SELECT 1 FROM shops WHERE name = 'Café') THEN\n    RAISE NOTICE 'no shop';\n  END IF;\nEND\n$$;\n");
    File sqlite("sql", "INSERT OR REPLACE INTO items (name, price) VALUES ('Bread', 3);\n");
    platform::settle();
    CHECK(psql.kind(0, "\\echo") == Kind::keyword);
    CHECK(psql.kind(0, "'Orders'") == Kind::string);
    CHECK(psql.kind(3, "IF") == Kind::keyword);
    CHECK(psql.kind(3, "1") == Kind::number);
    CHECK(psql.kind(3, "'Café'") == Kind::string);
    CHECK(psql.kind(3, "THEN") == Kind::keyword);
    CHECK(psql.kind(4, "RAISE") == Kind::keyword);
    CHECK(psql.kind(4, "'no shop'") == Kind::string);
    CHECK(sqlite.kind(0, "REPLACE") == Kind::keyword);
    CHECK(sqlite.kind(0, "'Bread'") == Kind::string);
    CHECK(sqlite.kind(0, "3") == Kind::number);
}

TEST_CASE("what is nested deeper than the search for colours goes keeps its texts and numbers too") {
    std::string chain = "add(\"first\", 1)";
    for (int i = 0; i < 3'000; ++i) chain += "(a)";
    File file("javascript", chain + "(\"last\")\n");
    platform::settle();
    CHECK(file.kind(0, "\"first\"") == Kind::string); // three thousand levels down
    CHECK(file.kind(0, "1") == Kind::number);
    CHECK(file.kind(0, "\"last\"") == Kind::string);
}

TEST_CASE("a text that is still open is no row of keywords") {
    File script("javascript", "let t = `for in ${a}\n");
    File page("html", "<p>for if while</p>\n<div <p class=for>while 1 return</p>\n");
    platform::settle();
    CHECK(script.kind(0, "for") != Kind::keyword);
    CHECK(script.kind(0, "in") != Kind::keyword);
    CHECK(page.kind(1, "while") != Kind::keyword);
}

TEST_CASE("the places a parser had no use for are in order, and only where somebody looks") {
    constexpr std::string_view kText = "SELECT 1;\n\\echo 'a'\nSELECT 2;\n";
    CHECK(unread_words("sql", "SELECT 1;\n", 0, 10) == "");
    CHECK(unread_words("sql", kText, 0, kText.size()).find("echo") != std::string::npos);
    CHECK(unread_words("sql", kText, 0, 9) == "");
    CHECK(unread_words("sql", kText, 0, 0) == "");
}
