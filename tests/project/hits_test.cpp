// From the bytes of a file to the lines of the result list.
#include "platform/files.hpp"
#include "project/contents.hpp"
#include "project/hits.hpp"
#include "project/only_in.hpp"
#include "project/results.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

using namespace guoi;
using namespace guoi::project;

namespace {

std::vector<Hit> hits_of(const std::string& words, const std::string& text) {
    text::Matcher matcher({words});
    HitMaker maker(text, false);
    std::vector<Hit> out;
    matcher.each(text, [&](const text::Match& match) { return out.push_back(maker.make(match)), true; });
    return out;
}

std::string marked(const Hit& hit) { return hit.line.substr(0, hit.from) + "[" + hit.line.substr(hit.from, hit.to - hit.from) + "]" + hit.line.substr(hit.to); }

text::Range range(int line, int from, int to) { return {{line, from}, {line, to}}; }

OnlyIn only_in(const std::string& typed) { return {typed, "/work/bakery"}; }

FileHits file(std::size_t place, const std::string& name, std::size_t hits) {
    FileHits out;
    out.place = place;
    out.path = "/bakery/" + name;
    out.shown = name;
    out.hits.resize(hits);
    return out;
}

} // namespace

TEST_CASE("a match knows its line and its bytes, and shows the line without its indent") {
    const auto hits = hits_of("prix", "é prix\n\t\tle prix = prix\nprix");
    REQUIRE(hits.size() == 4);
    CHECK(hits[0].range == range(0, 3, 7)); // é takes two bytes
    CHECK(hits[1].range == range(1, 5, 9));
    CHECK(hits[2].range == range(1, 12, 16));
    CHECK(hits[3].range == range(2, 0, 4)); // no line break at the end
    CHECK(marked(hits[1]) == "le [prix] = prix");
    CHECK(marked(hits[2]) == "le prix = [prix]");
}

TEST_CASE("a very long line is cut around the match, never through a letter") {
    std::string text;
    for (int i = 0; i < 1000; ++i) text += "é";
    text += "here";
    for (int i = 0; i < 1000; ++i) text += "€";
    const auto hits = hits_of("here", text);
    REQUIRE(hits.size() == 1);
    CHECK(hits[0].range == range(0, 2000, 2004));
    CHECK(hits[0].line.size() < 400);
    CHECK(text::valid_utf8(hits[0].line));
    CHECK(marked(hits[0]).find("é[here]€") != std::string::npos);
    CHECK(hits[0].line.starts_with("\u2026"));
    CHECK(hits[0].line.ends_with("\u2026"));
}

TEST_CASE("a match over several lines shows the first one") {
    text::Matcher matcher({.words = R"(one\n\s+two)", .pattern = true});
    const std::string text = "x = one\n  two + one\n two";
    HitMaker maker(text, true);
    std::vector<Hit> hits;
    matcher.each(text, [&](const text::Match& match) { return hits.push_back(maker.make(match)), true; });
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].range == text::Range{{0, 4}, {1, 5}});
    CHECK(hits[1].range == text::Range{{1, 8}, {2, 4}});
    CHECK(marked(hits[0]) == "x = [one]");
    CHECK(hits[0].groups == std::vector<std::string>{"one\n  two"});
}

TEST_CASE("a file is searched as the editor shows it, whatever it uses on disk") {
    CHECK(contents_of("a\r\nb\r\n").text == "a\nb\n");
    CHECK(contents_of("a\r\nb\n").text == "a\r\nb\n"); // both kinds: left as they are
    CHECK(contents_of("\xEF\xBB\xBFone").text == "one");
    CHECK(contents_of("caf\xE9").text == "café");
    CHECK(contents_of(std::string("\xFF\xFE" "a\0b\0", 6)).text == "ab");
    CHECK(contents_of(std::string("\x7F" "ELF\0\1", 6)).kind == Contents::Kind::no_text);
    CHECK(contents_of("").kind == Contents::Kind::text);
}

TEST_CASE("only the files that are asked for are searched") {
    CHECK(only_in("").takes("shop/orders.py"));
    CHECK(only_in("*.py").takes("shop/orders.py"));
    CHECK_FALSE(only_in("*.py").takes("web/App.tsx"));
    CHECK(only_in("*.py, *.tsx").takes("web/App.tsx"));
    CHECK(only_in("shop/").takes("shop/tests/orders.py"));
    CHECK(only_in("shop/").takes("old/shop/orders.py"));
    CHECK_FALSE(only_in("shop/").takes("shop.py"));
    CHECK(only_in("/shop").takes("shop/orders.py"));
    CHECK_FALSE(only_in("/shop").takes("old/shop/orders.py"));
    CHECK(only_in("./shop/orders.py").takes("shop/orders.py"));
    // A word alone, the way people type it.
    CHECK(only_in("test").takes("shop/test_orders.py"));
    CHECK(only_in("test").takes("tests/orders.py"));
    CHECK(only_in(".py").takes("orders.py"));
    CHECK_FALSE(only_in("test").takes("shop/orders.py"));
}

TEST_CASE("files can be left out of a search") {
    CHECK(only_in("!test").takes("shop/orders.py"));
    CHECK_FALSE(only_in("!test").takes("shop/test_orders.py"));
    CHECK_FALSE(only_in("*.py, !test").takes("shop/test_orders.py"));
    CHECK(only_in("*.py, ! test/").takes("shop/test_orders.py"));
    CHECK(only_in(" , ,").takes("shop/orders.py"));
}

TEST_CASE("a path that was copied somewhere else can be searched") {
    CHECK(only_in("/work/bakery/shop").takes("shop/orders.py"));
    CHECK_FALSE(only_in("/work/bakery/shop").takes("old/shop/orders.py"));
    CHECK(only_in("*.txt, /work/bakery/shop/orders.py").takes("shop/orders.py"));
    CHECK_FALSE(only_in("!/work/bakery/shop/").takes("shop/orders.py"));
    CHECK_FALSE(only_in("/work/bakery2/shop").takes("shop/orders.py"));
    CHECK(OnlyIn("~/bakery/shop", (platform::home_folder() / "bakery").string()).takes("shop/orders.py"));
    // The whole project.
    CHECK(only_in("/work/bakery").takes("shop/orders.py"));
    CHECK(only_in("./").takes("shop/orders.py"));
}

TEST_CASE("brackets are part of a name, or a choice of letters") {
    CHECK(only_in("[id]").takes("app/[id]/page.tsx"));
    CHECK(only_in("app/[id]/").takes("app/[id]/page.tsx"));
    CHECK(only_in("/work/bakery/app/[id]/page.tsx").takes("app/[id]/page.tsx"));
    CHECK(only_in("[...sl").takes("app/[...slug]/page.tsx"));
    CHECK_FALSE(only_in("[id]").takes("app/orders/page.tsx"));
    CHECK(only_in("*.[ch]").takes("src/main.c"));
    CHECK_FALSE(only_in("*.[ch]").takes("src/main.d"));
    CHECK(only_in("part[12]").takes("part2"));
}

TEST_CASE("results stay in the order of the project, whoever finds them first") {
    Results results;
    std::vector<FileHits> some, more;
    some.push_back(file(7, "c", 1));
    some.push_back(file(2, "a", 2));
    more.push_back(file(4, "b", 3));
    results.add(std::move(some));
    results.add(std::move(more));
    CHECK(results.files()[0].shown == "a");
    CHECK(results.files()[1].shown == "b");
    CHECK(results.files()[2].shown == "c");
    CHECK(results.hits() == 6);
    CHECK(results.rows() == 9);
}

TEST_CASE("each row of the results is a file or one of its matches") {
    Results results;
    std::vector<FileHits> some;
    some.push_back(file(1, "a", 2));
    some.push_back(file(2, "b", 1));
    results.add(std::move(some));
    CHECK(results.row(0) == Results::Row{0, std::nullopt});
    CHECK(results.row(2) == Results::Row{0, 1});
    CHECK(results.row(3) == Results::Row{1, std::nullopt});
    CHECK(results.row(4) == Results::Row{1, 0});
    CHECK(results.number_of({1, 0}) == 4);
    results.set_open(0, false);
    CHECK(results.rows() == 3);
    CHECK(results.row(1) == Results::Row{1, std::nullopt});
    CHECK(results.number_of({0, 1}) == 0); // its matches are not shown: the file itself
    results.change({{"/bakery/a", {}}});
    CHECK(results.files().size() == 1);
    CHECK(results.hits() == 1);
}

TEST_CASE("a row is found again after others came and went, or the one that took its place") {
    Results results;
    std::vector<FileHits> some;
    some.push_back(file(1, "a", 1));
    some.push_back(file(4, "b", 3));
    some.push_back(file(9, "c", 1));
    for (int i = 0; i < 3; ++i) some[1].hits[static_cast<std::size_t>(i)].range = range(i * 10, 0, 1);
    results.add(std::move(some));
    const Results::Spot second = results.spot_of({1, 1});

    std::vector<FileHits> more;
    more.push_back(file(0, "0", 1));
    results.add(std::move(more));
    CHECK(results.nearest(second) == Results::Row{2, 1});
    CHECK(results.find(second) == Results::Row{2, 1}); // it is still there itself

    std::vector<Hit> left(2);
    left[0].range = range(0, 0, 1);
    left[1].range = range(21, 0, 1);
    results.change({{"/bakery/b", left}}); // the second match was replaced
    CHECK(results.nearest(second) == Results::Row{2, 1});
    CHECK_FALSE(results.find(second));
    left.pop_back();
    results.change({{"/bakery/b", left}});
    CHECK(results.nearest(second) == Results::Row{2, 0}); // the last one of the file
    results.change({{"/bakery/b", {}}});
    CHECK(results.nearest(second) == Results::Row{2, 0}); // the first one of the next file
    results.change({{"/bakery/c", {}}});
    CHECK(results.nearest(second) == Results::Row{1, 0}); // the last row of all
    results.clear();
    CHECK_FALSE(results.nearest(second));
    CHECK_FALSE(results.find(second));
}

TEST_CASE("files that were closed stay closed after the same search again") {
    Results before, now;
    for (Results* results : {&before, &now}) {
        std::vector<FileHits> some;
        some.push_back(file(1, "a", 2));
        some.push_back(file(2, "b", 1));
        results->add(std::move(some));
    }
    before.set_open(0, false);
    now.close_like(before);
    CHECK_FALSE(now.files()[0].open);
    CHECK(now.rows() == 3);
}

TEST_CASE("in a narrow row the line begins later, so that the match can be seen") {
    const LetterWidth all_alike = [](std::string_view) { return 1.0f; };
    const auto hits = hits_of("prix", "def total(panier): return somme(ligne.prix for ligne in panier)");
    REQUIRE(hits.size() == 1);
    CHECK(marked(fitted(hits[0], 70, all_alike)) == marked(hits[0]));
    const Hit narrow = fitted(hits[0], 24, all_alike);
    CHECK(marked(narrow) == "\u2026ligne.[prix] for ligne in panier)");
    // Nothing comes after it: what stands before gets the room.
    const auto last = hits_of("fin", "Le début, le milieu et la fin");
    CHECK(marked(fitted(last[0], 17, all_alike)) == "\u2026milieu et la [fin]");
    // A match longer than the row still starts in it.
    const auto wide = hits_of("milieu et la fin", "Le début, le milieu et la fin");
    CHECK(marked(fitted(wide[0], 10, all_alike)) == "\u2026[milieu et la fin]");
    // Nothing is left out before this one, so there are no dots that say so.
    const auto first = hits_of("Le début", "Le début, le milieu et la fin");
    CHECK(marked(fitted(first[0], 5, all_alike)) == "[Le début], le milieu et la fin");
}

TEST_CASE("wide letters and the dots at the end never push the match out of a narrow row") {
    const LetterWidth letter = [](std::string_view one) { return one >= "A" && one <= "Z" ? 2.0f : 1.0f; };
    for (const std::string line : {"SELECT name, SUM(PRICE) AS total", "SELECT total FROM ORDERS WHERE x > 0", "(i, l, t, j) in total, i"}) {
        const auto hits = hits_of("total", line);
        REQUIRE(hits.size() == 1);
        for (float room = 8; room < 60; ++room) {
            const Hit narrow = fitted(hits[0], room, letter);
            const float until = width_of(narrow.line.substr(0, narrow.to), letter);
            const float rest = std::min(width_of(narrow.line.substr(narrow.to), letter), 1.0f); // all of it, or dots
            CHECK_MESSAGE(until + rest <= room, room, ": ", marked(narrow));
        }
    }
}
