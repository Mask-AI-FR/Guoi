#include "support/bad_bytes.hpp"
#include "text/columns.hpp"
#include "text/encoding.hpp"
#include "text/matcher.hpp"
#include "text/text.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <string>

using namespace guoi;

namespace {

// Somebody types and deletes somewhere, in the text and in a plain string beside it.
void type_somewhere(text::Text& now, std::string& plain, std::string_view bytes, test::Chance& chance) {
    const text::Position place = now.position(chance() % (plain.size() + 1));
    const std::size_t at = now.offset(place);
    const std::size_t end = now.offset(now.position(at + (chance() % 3 == 0 ? chance() % 9000 : chance() % 9))); // never half a letter
    const std::size_t gone = end - at;
    const std::string added = text::cleaned(bytes.substr(chance() % (bytes.size() + 1), chance() % 3 == 0 ? 5000 : 9));
    now = now.apply({at, gone, added}).first;
    plain.replace(at, gone, added);
}

void check_against(const text::Text& now, const std::string& plain, test::Chance& chance) {
    CHECK(now.str() == plain);
    CHECK(now.line_count() == 1 + static_cast<int>(std::ranges::count(plain, '\n')));
    const std::size_t at = chance() % (plain.size() + 1);
    const text::Position place = now.position(at);
    const std::size_t letter = now.offset(place); // where the letter begins that `at` may be inside of
    CHECK((letter <= at && at - letter < 4));
    CHECK((letter == plain.size() || (static_cast<unsigned char>(plain[letter]) & 0xC0) != 0x80));
    const std::size_t start = now.line_start(place.line);
    CHECK(now.line(place.line) == plain.substr(start, now.line_end(place.line) - start));
}

} // namespace

TEST_CASE("any file opens as good text or not at all, and saving keeps every word") {
    using namespace std::string_literals;
    const test::BadBytes from{.examples = {"one\ntwo\r\nthree\n", "caf\xE9 \x80\x81\n", "\xEF\xBB\xBFx\ny", "\xFF\xFE"s + "a\0\n\0\x3D\xD8\x00\xDE"s + "b\0"s,
                                           "\xFE\xFF\0a\0\n"s, "a\rb\r\r\nc", ""},
                              .pieces = {"\r", "\r\n", "\xFF\xFE", "\xFE\xFF", "\xEF\xBB\xBF", "\xE9"},
                              .rounds = 1500};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        CHECK(text::valid_utf8(text::cleaned(bytes)));
        const text::Loaded loaded = text::from_bytes(bytes);
        if (loaded.binary) return;
        std::string plain = loaded.text.str();
        CHECK(text::valid_utf8(plain));
        CHECK(text::from_bytes(text::to_bytes(loaded.text, loaded.format)).text.str() == plain);
        text::Text now = loaded.text;
        for (int times = 0; times < 6; ++times) {
            type_somewhere(now, plain, bytes, chance);
            check_against(now, plain, chance);
        }
    });
}

TEST_CASE("a place in a line stays in the line, whatever the line is made of") {
    const test::BadBytes from{.examples = {"\tab\xC3\xA9\xE6\xBC\xA2\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x92\xBB" "e\xCC\x81 \xD7\xA9\xD7\x9C x",
                                           "\xF0\x9F\x87\xAB\xF0\x9F\x87\xB7\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD", "plain words"},
                              .pieces = {"\t", "\xCC\x81", "\xE2\x80\x8D", "\xEF\xB8\x8F", "\xF0\x9F\x87\xAB", "\xF0\x9F\x8F\xBD", "\xE2\x80\xAE", "\xF3\xA0\x81\xA7",
                                         "\xE1\x84\x80", "\xE1\x85\xA1"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        const std::string_view line = bytes.substr(0, 400);
        const int size = static_cast<int>(line.size());
        for (int at = 0, cell = 0; at < size;) {
            const text::Shown shown = text::shown_at(line, at, cell, 4);
            REQUIRE(shown.next > at);
            REQUIRE(shown.next <= size);
            cell += shown.cells;
            at = shown.next;
        }
        const auto inside = [size](int at) { return at >= 0 && at <= size; };
        const int at = static_cast<int>(chance() % (line.size() + 1));
        CHECK((inside(text::next_character(line, at)) && text::next_character(line, at) >= at));
        CHECK((inside(text::previous_character(line, at)) && text::previous_character(line, at) <= at));
        const int units = text::utf16_of_byte(line, at); // all of a letter that `at` is inside of
        CHECK((units >= 0 && units <= at + 1));
        CHECK(inside(text::byte_of_utf16(line, static_cast<int>(chance() % 3 == 0 ? chance() : chance() % 500))));
        const std::array far = {0.5F, -3.0F, 1e30F, std::numeric_limits<float>::infinity(), static_cast<float>(chance() % 300) / 3};
        CHECK(inside(text::byte_of_cell(line, far[chance() % far.size()], 4, chance() % 2 == 0)));
        CHECK(inside(at + text::decode(line, static_cast<std::size_t>(at)).bytes));
        CHECK(text::valid_utf8(text::all_seen(line)));
    });
}

TEST_CASE("no pattern takes for ever or finds something outside the text") {
    const test::BadBytes from{.examples = {"a+b\naab ab b\n", "(\\w+) (\\w+)\nhello there you\n", "(?<x>a)\\k<x>|^$\naa\n\nb", "[[:upper:]]\\b\nA b\n", "$price\na$price\n",
                                           "(?s).*\nx\ny", "(a+)+b\naaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaac\n"},
                              .pieces = {"(", ")", "*", "+", "{1,99}", "(?:", "(?=", "(?<!", "\\b", "\\Q", "\\E", "\\C", "(?R)", "(*UTF)", "(*ACCEPT)", "(*SKIP)",
                                         "(*LIMIT_MATCH=1)", "(?C1)", "\\K", "\\G", "\\X", "\\R", "|", "^", "$", "(?i)", "(a+)+b", "aaaaaaaaaaaaaaaa"},
                              .rounds = 1500};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        const std::size_t cut = std::min(bytes.find('\n'), bytes.size());
        text::Matcher matcher({std::string(bytes.substr(0, cut)), chance() % 2 == 0, chance() % 3 == 0, chance() % 3 != 0});
        if (!matcher.trouble().empty()) return;
        const std::string text = text::cleaned(bytes.substr(std::min(cut + 1, bytes.size())));
        int found = 0;
        (void)matcher.each(text, [&](const text::Match& match) {
            REQUIRE(match.start <= match.end);
            REQUIRE(match.end <= text.size());
            (void)text::fill_in("$1-${2}\\n$&$$", match.groups);
            return ++found < 500;
        });
    });
}
