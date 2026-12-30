#include "text/columns.hpp"
#include "text/encoding.hpp"
#include "text/text.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <string>

using namespace guoi::text;

TEST_CASE("an empty text has one empty line") {
    const Text text;
    CHECK(text.size() == 0);
    CHECK(text.line_count() == 1);
    CHECK(text.line(0).empty());
    CHECK(text.position(10) == Position{0, 0});
    CHECK(text.offset({5, 5}) == 0);
    CHECK(text.block_at(0).empty());
}

TEST_CASE("lines and places") {
    const Text text("one\ntwo\n\nfour");
    CHECK(text.line_count() == 4);
    CHECK(text.line(1) == "two");
    CHECK(text.line(2).empty());
    CHECK(text.line(3) == "four");
    CHECK(text.line(4).empty());
    CHECK(text.line_start(3) == 9);
    CHECK(text.line_end(1) == 7);
    CHECK(text.position(3) == Position{0, 3});
    CHECK(text.position(4) == Position{1, 0});
    CHECK(text.offset({1, 99}) == 7);
    CHECK(text.offset({99, 0}) == text.size());
    CHECK(text.slice(2, 6) == "e\ntw");
}

TEST_CASE("a copy stays as it was") {
    const Text before("hello world");
    const Text after = before.replace(5, 6, " there");
    CHECK(before.str() == "hello world");
    CHECK(after.str() == "hello there");
}

TEST_CASE("a change tells every kind of place") {
    const Text before("ab\ncd\nef");
    const auto [after, change] = before.apply({1, 4, "X\nYY\nZ"});
    CHECK(after.str() == "aX\nYY\nZ\nef");
    CHECK(change.start == Position{0, 1});
    CHECK(change.old_end == Position{1, 2});
    CHECK(change.new_end == Position{2, 1});
    CHECK(change.added == 6);
}

TEST_CASE("many random edits give the same text as a plain string") {
    std::mt19937 random(7);
    std::string plain;
    for (int i = 0; i < 3000; ++i) plain += (i % 7 == 0) ? "line é\n" : "abc ";
    Text text(plain);
    for (int i = 0; i < 4000; ++i) {
        const std::size_t at = random() % (plain.size() + 1);
        const std::size_t removed = std::min<std::size_t>(random() % 40, plain.size() - at);
        const std::string inserted = i % 3 == 0 ? "x\ny" : (i % 50 == 0 ? std::string(3000, 'q') : "z");
        plain.replace(at, removed, inserted);
        text = text.replace(at, removed, inserted);
    }
    REQUIRE(text.str() == plain);
    CHECK(text.line_count() == std::count(plain.begin(), plain.end(), '\n') + 1);
    std::string joined;
    for (int i = 0; i < text.line_count(); ++i) joined += (i ? "\n" : "") + text.line(i);
    CHECK(joined == plain);
    for (std::size_t at = 0; at < plain.size(); at += 997) {
        CHECK(text.block_at(at).front() == plain[at]);
        CHECK(text.offset(text.position(at)) == at);
    }
}

TEST_CASE("characters are never cut in two between blocks") {
    std::string plain;
    for (int i = 0; i < 3000; ++i) plain += "é€😀";
    const Text text(plain);
    text.each_block(0, text.size(), [](std::string_view block) { CHECK(valid_utf8(block)); });
}

TEST_CASE("bytes, UTF-16 units and cells") {
    const std::string line = "a\té😀b";
    CHECK(utf16_of_byte(line, static_cast<int>(line.size()) - 1) == 5);
    CHECK(byte_of_utf16(line, 5) == static_cast<int>(line.size()) - 1);
    CHECK(cell_of_byte(line, 2, 4) == 4);
    CHECK(cell_of_byte(line, static_cast<int>(line.size()), 4) == 8);
    CHECK(byte_of_cell(line, 0.4f, 4, true) == 0);
    CHECK(byte_of_cell(line, 0.6f, 4, true) == 1);
    CHECK(byte_of_cell(line, 99, 4, true) == static_cast<int>(line.size()));
}

TEST_CASE("an accent belongs to its letter") {
    const std::string line = "e\u0301x";
    CHECK(next_character(line, 0) == 3);
    CHECK(previous_character(line, 3) == 0);
    CHECK(previous_character(line, 4) == 3);
}

TEST_CASE("signs nobody can see still take a cell, so the caret can stand next to them") {
    const std::string line = "a\x1b[0m";
    CHECK(cell_of_byte(line, 2, 4) == 2);
    CHECK(byte_of_cell(line, 1.4f, 4, true) == 1);
    CHECK(is_control(0x1b));
    CHECK_FALSE(is_control(U'\t'));
}

TEST_CASE("a sign that hides, or turns the line around, takes a cell and has a picture") {
    const std::string line = "a\u202Eb\u2066c\u200Bd\u3164e\U000E0041";
    CHECK(cell_of_byte(line, static_cast<int>(line.size()), 4) == 10);
    CHECK(next_character(line, 0) == 1);
    CHECK(previous_character(line, static_cast<int>(line.size())) == static_cast<int>(line.size()) - 4);
    CHECK(all_seen(line) == "a\uFFFDb\uFFFDc\uFFFDd\uFFFDe\uFFFD");
    CHECK(all_seen("\x1b[31m\tred\n") == "\u241B[31m\tred\n");
    // Writing needs these: Persian words, emoji and their colours, accents, the narrow space before a euro.
    for (const std::string words : {"\u0645\u06CC\u200C\u062E\u0648\u0627\u0647\u0645", "\U0001F469\u200D\U0001F373", "\u2764\uFE0F", "e\u0301", "10\u202F\u20AC"}) {
        CHECK(all_seen(words) == words);
    }
}

TEST_CASE("bytes that only look like a sign are none") {
    // Half of a pair of UTF-16, a number past the last sign, and "/" in three bytes instead of one.
    for (const std::string bytes : {"\xED\xA0\x80", "\xF4\x90\x80\x80", "\xE0\x80\xAF"}) {
        CHECK((decode(bytes, 0).codepoint == 0xFFFD && decode(bytes, 0).bytes == 1));
        CHECK_FALSE(valid_utf8(bytes));
        CHECK(valid_utf8(all_seen("a" + bytes + "\xFF")));
    }
    CHECK(decode("\xF4\x8F\xBF\xBF", 0).codepoint == 0x10FFFF);
    CHECK(decode("\xED\x9F\xBF", 0).codepoint == 0xD7FF);
    CHECK(decode("\xEE\x80\x80", 0).codepoint == 0xE000);
    CHECK(all_seen("a\xFF.py") == "a\uFFFD.py");
}

TEST_CASE("a sign turned into an emoji is two cells wide, as it is drawn") {
    const std::string line = "\u2764\uFE0Fx";
    CHECK(cell_of_byte(line, 6, 4) == 2);
    CHECK(cell_of_byte(line, 7, 4) == 3);
    CHECK(shown_at(line, 0, 0, 4).next == 6);
    CHECK(shown_at("\t", 0, 3, 4).cells == 1);
}

TEST_CASE("encodings survive a round trip") {
    const auto same = [](const std::string& bytes, Encoding encoding, LineEnding ending) {
        const Loaded loaded = from_bytes(bytes);
        CHECK_FALSE(loaded.binary);
        CHECK(loaded.format.encoding == encoding);
        CHECK(loaded.format.line_ending == ending);
        CHECK(to_bytes(loaded.text, loaded.format) == bytes);
    };
    same("plain\n", Encoding::utf8, LineEnding::lf);
    same("a\r\nb\r\n", Encoding::utf8, LineEnding::crlf);
    same("a\r\nb\n", Encoding::utf8, LineEnding::lf); // mixed: kept as it is
    same("\xEF\xBB\xBFhi", Encoding::utf8_bom, LineEnding::lf);
    same(std::string("\xFF\xFEh\0i\0", 6), Encoding::utf16_le, LineEnding::lf);
    same(std::string("\xFE\xFF\0h\0i", 6), Encoding::utf16_be, LineEnding::lf);
    same("caf\xE9 \x80 \x81", Encoding::windows_1252, LineEnding::lf);
}

TEST_CASE("files that are not text are refused, broken UTF-16 too") {
    CHECK(from_bytes(std::string("\x7F" "ELF\0\0", 6)).binary);
    CHECK(from_bytes(std::string("\xFF\xFEh\0i", 5)).binary);
}

TEST_CASE("the start of a file says that it is not text, or leaves it open") {
    CHECK(surely_binary(std::string("\x7F" "ELF\0\0", 6)));
    CHECK_FALSE(surely_binary("plain words"));
    // Half of a sign that takes four bytes in UTF-16.
    CHECK_FALSE(surely_binary(std::string("\xFF\xFEh\0\x3E\xD8", 6)));
    CHECK_FALSE(surely_binary(std::string("\xEF\xBB\xBF" "a\0", 5)));
}

TEST_CASE("saving tells when the encoding cannot hold a character") {
    int lost = 0;
    CHECK(to_bytes(Text("a→b"), {Encoding::windows_1252, LineEnding::lf}, &lost) == "a?b");
    CHECK(lost == 1);
}

TEST_CASE("a column inside a letter means the start of that letter") {
    // A server that answers about an older text can name any column.
    const Text text("aé漢b\né");
    CHECK(text.offset({0, 1}) == 1);
    CHECK(text.offset({0, 2}) == 1);
    CHECK(text.offset({0, 3}) == 3);
    CHECK(text.offset({0, 5}) == 3);
    CHECK(text.offset({0, 7}) == 7);
    CHECK(text.offset({1, 1}) == 8);
    CHECK(text.offset({1, 9}) == text.size());
}

TEST_CASE("words of another program become valid text with one kind of line break") {
    CHECK(cleaned("one\r\ntwo\rthree\n") == "one\ntwo\nthree\n");
    CHECK(cleaned("caf\xC3\xA9") == "café");
    CHECK(cleaned("caf\xE9!") == "caf\xEF\xBF\xBD!"); // a byte that is no letter gets the sign for that
    CHECK(cleaned("").empty());
}
