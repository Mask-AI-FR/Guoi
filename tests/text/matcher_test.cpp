#include "text/matcher.hpp"

#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <string>
#include <vector>

using namespace guoi::text;

namespace {

// Everything that is found, with the matches in square brackets.
std::string marked(const SearchFor& wanted, const std::string& text) {
    Matcher matcher(wanted);
    if (!matcher.trouble().empty()) return matcher.trouble();
    std::string out;
    std::size_t done = 0;
    const auto end = matcher.each(text, [&](const Match& match) {
        out += text.substr(done, match.start - done) + "[" + text.substr(match.start, match.end - match.start) + "]";
        done = match.end;
        return true;
    });
    return end == Matcher::End::too_hard ? "too hard" : out + text.substr(done);
}

SearchFor pattern(const std::string& words) { return {.words = words, .match_case = true, .pattern = true}; }

} // namespace

TEST_CASE("words are found in big and small letters, or only as they were typed") {
    CHECK(marked({"price"}, "price Price PRICE prices") == "[price] [Price] [PRICE] [price]s");
    CHECK(marked({.words = "Price", .match_case = true}, "price Price PRICE") == "price [Price] PRICE");
}

TEST_CASE("letters with accents have big and small ones too") {
    CHECK(marked({"café"}, "un CAFÉ, deux cafés, trois cafe") == "un [CAFÉ], deux [café]s, trois cafe");
    CHECK(marked({"straße"}, "Straße 3") == "[Straße] 3");
    CHECK(marked({.words = "é", .match_case = true}, "é É") == "[é] É");
}

TEST_CASE("the signs of a pattern mean themselves in plain words") {
    CHECK(marked({"a.b(c)*[1]\\d$"}, "axb a.b(c)*[1]\\d$ a.b") == "axb [a.b(c)*[1]\\d$] a.b");
    CHECK(marked({.words = "a.b", .whole_word = true}, "a.b axb a.bc") == "[a.b] axb a.bc");
}

TEST_CASE("a whole word has no letter beside it") {
    const SearchFor cat{.words = "cat", .whole_word = true};
    CHECK(marked(cat, "cat concat cats cat's (cat) cat_1 cat") == "[cat] concat cats [cat]'s ([cat]) cat_1 [cat]");
    CHECK(marked({.words = "caf", .whole_word = true}, "café caf") == "café [caf]");
    // A sign at the end of the words needs nothing beside it.
    CHECK(marked({.words = "$price", .whole_word = true}, "a$price $prices $price;") == "a[$price] $prices [$price];");
    CHECK(marked({.words = "f(", .whole_word = true}, "f(x) if(x)") == "[f(]x) if(x)");
}

TEST_CASE("a pattern stays inside its line") {
    // Else tidying up the ends of lines would delete the empty lines too.
    CHECK(marked(pattern(R"(\s+$)"), "one  \n\n\ntwo\t\n") == "one[  ]\n\n\ntwo[\t]\n");
    CHECK(marked(pattern("[^x]+"), "ab\ncd") == "[ab]\n[cd]");
    CHECK(marked(pattern("^b"), "ab\nba\nb") == "ab\n[b]a\n[b]");
}

TEST_CASE("a pattern that asks for a line break may cross lines") {
    CHECK(marked(pattern(R"(one\ntwo)"), "one\ntwo\nthree") == "[one\ntwo]\nthree");
    CHECK(marked(pattern("(?s)e.t"), "one\ntwo") == "on[e\nt]wo");
    CHECK(marked(pattern(R"(a\\nb)"), "a\\nb") == "[a\\nb]"); // a backslash and an n
}

TEST_CASE("the end of a line is found in files with both kinds of line ends") {
    CHECK(marked(pattern("a$"), "a\r\nba\nab") == "[a]\r\nb[a]\nab");
}

TEST_CASE("letters of every language are letters for a pattern") {
    CHECK(marked(pattern(R"(\w+)"), "été à Noël") == "[été] [à] [Noël]");
    CHECK(marked(pattern("."), "é€") == "[é][€]");
}

TEST_CASE("a pattern can be a whole word too") {
    CHECK(marked({.words = "a|cat", .whole_word = true, .pattern = true}, "a cat concat ab") == "[a] [cat] concat ab");
    CHECK(Matcher({.words = "a)(b", .whole_word = true, .pattern = true}).trouble() != "");
}

TEST_CASE("a match without any text does not go on for ever") {
    CHECK(marked(pattern("x*"), "aéx") == "[]a[]é[x][]");
    CHECK(marked(pattern("^"), "a\nb") == "[]a\n[]b");
}

TEST_CASE("a wrong pattern says what is wrong") {
    CHECK(Matcher(pattern("(ab")).trouble() == "This pattern does not work: missing closing parenthesis");
    CHECK(Matcher(pattern("[a")).trouble() != "");
    CHECK(Matcher(pattern("*a")).trouble() != "");
    CHECK(Matcher(pattern("a+b")).trouble().empty());
    CHECK(Matcher(pattern("((a{1,999}){1,999}){1,999}")).trouble() != ""); // would need gigabytes
}

TEST_CASE("a whole page of text is too long to search for, and that is what it says") {
    const std::string page(5000, 'x');
    CHECK(Matcher({page}).trouble() == "This is too long to search for");
    CHECK(Matcher({.words = page, .whole_word = true}).trouble() == "This is too long to search for");
    CHECK(Matcher(pattern(page)).trouble() == "This is too long to search for");
    CHECK(Matcher({std::string(3000, 'x')}).trouble().empty());
}

TEST_CASE("a pattern that would never end is stopped") {
    const std::string text = "start\n" + std::string(200, 'x') + "zy\nend";
    const auto start = std::chrono::steady_clock::now();
    CHECK(marked(pattern("(x+x+)+y"), text) == "too hard");
    CHECK(marked(pattern("^(([a-z])+.)+[A-Z]([a-z])+$"), std::string(2000, 'a')) == "too hard");
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(2));
}

TEST_CASE("a match is found wherever it stands in a long line") {
    // A long line is searched in steps; no match may get lost between two of them.
    for (std::size_t before = 480; before < 540; ++before) {
        const std::string letters = std::string(before, 'x') + "\u00e9\u00e9";
        CHECK(marked(pattern("\u00e9fo+"), letters + "foo" + letters + "fo") == letters.substr(0, before + 2) + "[\u00e9foo]" + letters.substr(0, before + 2) + "[\u00e9fo]");
    }
    const std::string far(600, 'x');
    CHECK(marked(pattern("^x|x$"), far) == "[x]" + far.substr(2) + "[x]");
    CHECK(marked(pattern("\\Gab"), "abab" + far + "ab") == "[ab][ab]" + far + "ab");
}

TEST_CASE("a search can be stopped in the middle of a very long line") {
    // From every place this pattern reads all the rest of the line again, which
    // takes half a minute here.
    const std::string line(200'000, 'x');
    const std::atomic<bool> stop{true};
    const auto start = std::chrono::steady_clock::now();
    const auto end = Matcher(pattern("(?:[a-z][a-z])+[0-9]")).each(line, [](const Match&) { return true; }, &stop);
    CHECK(end == Matcher::End::stopped);
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(4));
}

TEST_CASE("a search can be stopped at any match") {
    Matcher matcher({"a"});
    int seen = 0;
    CHECK(matcher.each("aaaa", [&](const Match&) { return ++seen < 2; }) == Matcher::End::stopped);
    CHECK(seen == 2);
}

TEST_CASE("a replacement takes what the brackets caught") {
    const std::vector<std::string_view> groups = {"total = 3", "total", "3", ""};
    CHECK(fill_in("$2 is $1", groups) == "3 is total");
    CHECK(fill_in("<$&> $0", groups) == "<total = 3> total = 3");
    CHECK(fill_in("$$1 costs $3nothing", groups) == "$1 costs nothing");
    CHECK(fill_in("$12 $7 $", groups) == "total2 $7 $"); // no such brackets: left as it is
    CHECK(fill_in(R"(a\tb\nc\\n\d)", groups) == "a\tb\nc\\n\\d");
}

TEST_CASE("brackets that caught nothing are empty in a replacement") {
    Matcher matcher(pattern("(a)|(b)|(c)"));
    std::vector<std::string> out;
    matcher.each("abc", [&](const Match& match) { return out.push_back(fill_in("<$1$2$3>", match.groups)), true; });
    CHECK(out == std::vector<std::string>{"<a>", "<b>", "<c>"});
}
