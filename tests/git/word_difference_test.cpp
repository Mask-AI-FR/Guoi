#include "git/word_difference.hpp"
#include "work_time.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi::git;

namespace {

// "return [int](price)": the line with its marked words in brackets.
std::string marked(std::string_view line, const std::vector<Piece>& pieces) {
    std::string out;
    int at = 0;
    for (const Piece& piece : pieces) {
        out += std::string(line.substr(static_cast<std::size_t>(at), static_cast<std::size_t>(piece.from - at))) + "[";
        out += std::string(line.substr(static_cast<std::size_t>(piece.from), static_cast<std::size_t>(piece.to - piece.from))) + "]";
        at = piece.to;
    }
    return out + std::string(line.substr(static_cast<std::size_t>(at)));
}

std::string shown(std::string_view before, std::string_view now) {
    const WordMarks marks = changed_words(before, now);
    return marked(before, marks.before) + " -> " + marked(now, marks.now);
}

} // namespace

TEST_CASE("the changed word is marked, nothing around it") {
    CHECK(shown("    return int(price * (1 + rate))", "    return round(price * (1 + rate))") == "    return [int](price * (1 + rate)) ->     return [round](price * (1 + rate))");
    CHECK(shown("a = old_name + 1", "a = new_name + 1") == "a = [old_name] + 1 -> a = [new_name] + 1");
}

TEST_CASE("an added word is marked on its side only") {
    CHECK(shown("call(a, b)", "call(a, b, more)") == "call(a, b) -> call(a, b[, more])");
}

TEST_CASE("words next to each other become one mark") {
    CHECK(shown("x = one two; keep this part", "x = three four; keep this part") == "x = [one two]; keep this part -> x = [three four]; keep this part");
}

TEST_CASE("changed spaces are marked when nothing else changed") {
    CHECK(shown("  a = 1", "      a = 1") == "[  ]a = 1 -> [      ]a = 1");
}

TEST_CASE("lines that share nearly nothing get no marks") {
    CHECK(changed_words("alpha beta", "gamma delta(1)").before.empty());
    CHECK(changed_words("alpha beta", "gamma delta(1)").now.empty());
}

TEST_CASE("letters of other languages stay whole") {
    CHECK(shown("print(\"caf\u00e9 cr\u00e8me\")", "print(\"caf\u00e9 noir\")") == "print(\"caf\u00e9 [cr\u00e8me]\") -> print(\"caf\u00e9 [noir]\")");
}

TEST_CASE("each old line finds the new one it became") {
    const std::vector<std::string_view> before = {"    one = first(a)\n", "    two = second(b)\n"};
    const std::vector<std::string_view> now = {"    # a new remark\n", "    one = first(a, 1)\n", "\n", "    two = second(b, 2)\n"};
    CHECK(pair_lines(before, now) == std::vector<LinePair>{{0, 1}, {1, 3}});
}

TEST_CASE("the label lines of the drawing stay without marks") {
    const std::vector<std::string_view> before = {"    return str(price / 100) + \" \u20ac\"\n"};
    const std::vector<std::string_view> now = {"    euros, cents = divmod(price, 100)\n", "    return f\"{euros},{cents:02d} \u20ac\"\n"};
    CHECK(pair_lines(before, now).empty());
}

TEST_CASE("fifty thousand changed lines are marked in a moment") {
    std::string before_text;
    std::string now_text;
    for (int i = 0; i < 50'000; ++i) {
        before_text += "    value_" + std::to_string(i) + " = compute(first, " + std::to_string(i) + ")\n";
        now_text += "    value_" + std::to_string(i) + " = calculate(first, " + std::to_string(i) + ")\n";
    }
    const WorkTime time;
    const auto before = split_lines(before_text);
    const auto now = split_lines(now_text);
    const auto blocks = line_difference(before, now);
    const AllMarks marks = mark_words(before, now, blocks);
    const double seconds = time.seconds();
    CHECK(marks.before.size() == 50'000);
    MESSAGE("words in ", seconds);
    CHECK(seconds < 3);
}
