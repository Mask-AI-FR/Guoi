#include "git/line_difference.hpp"
#include "work_time.hpp"

#include <doctest/doctest.h>

#include <random>
#include <string>

using namespace guoi::git;

namespace {

std::vector<Block> compare(std::string_view before, std::string_view now) { return line_difference(split_lines(before), split_lines(now)); }

// The new text, made from the old one and the difference alone.
std::string apply(const std::vector<std::string_view>& before, const std::vector<std::string_view>& now, const std::vector<Block>& blocks) {
    std::string out;
    int at = 0;
    for (const Block& block : blocks) {
        for (; at < block.before; ++at) out += before[static_cast<std::size_t>(at)];
        for (int i = 0; i < block.added; ++i) out += now[static_cast<std::size_t>(block.now + i)];
        at += block.removed;
    }
    for (; at < static_cast<int>(before.size()); ++at) out += before[static_cast<std::size_t>(at)];
    return out;
}

int changed_lines(const std::vector<Block>& blocks) {
    int out = 0;
    for (const Block& block : blocks) out += block.removed + block.added;
    return out;
}

// As a person reads it: "-old", "+new", " same".
std::string shown(std::string_view before_text, std::string_view now_text) {
    const auto before = split_lines(before_text);
    const auto now = split_lines(now_text);
    std::string out;
    int at = 0;
    const auto put = [&out](char sign, std::string_view line) { (out += sign) += std::string(line); };
    for (const Block& block : line_difference(before, now)) {
        for (; at < block.before; ++at) put(' ', before[static_cast<std::size_t>(at)]);
        for (int i = 0; i < block.removed; ++i) put('-', before[static_cast<std::size_t>(at++)]);
        for (int i = 0; i < block.added; ++i) put('+', now[static_cast<std::size_t>(block.now + i)]);
    }
    for (; at < static_cast<int>(before.size()); ++at) put(' ', before[static_cast<std::size_t>(at)]);
    return out;
}

std::string random_text(std::mt19937& dice, int lines, int kinds) {
    std::string out;
    for (int i = 0; i < lines; ++i) out += "line " + std::to_string(dice() % static_cast<unsigned>(kinds)) + "\n";
    return out;
}

std::string with_changes(std::mt19937& dice, const std::string& text, int changes) {
    auto lines = split_lines(text);
    std::vector<std::string> own(lines.begin(), lines.end());
    for (int i = 0; i < changes && !own.empty(); ++i) {
        const auto at = own.begin() + static_cast<long>(dice() % own.size());
        switch (dice() % 3) {
        case 0: own.erase(at); break;
        case 1: own.insert(at, "new " + std::to_string(dice() % 50) + "\n"); break;
        default: *at = "other " + std::to_string(dice() % 50) + "\n";
        }
    }
    std::string out;
    for (const std::string& line : own) out += line;
    return out;
}

} // namespace

TEST_CASE("equal texts have no difference, and empty ones work") {
    CHECK(compare("a\nb\n", "a\nb\n").empty());
    CHECK(compare("", "").empty());
    CHECK(compare("", "a\nb\n") == std::vector<Block>{{0, 0, 0, 2}});
    CHECK(compare("a\nb\n", "") == std::vector<Block>{{0, 2, 0, 0}});
    CHECK(compare("a\nb\nc\n", "a\nB\nc\n") == std::vector<Block>{{1, 1, 1, 1}});
}

TEST_CASE("a missing line break at the end counts as a change of that line") {
    CHECK(compare("a\nb", "a\nb\n") == std::vector<Block>{{1, 1, 1, 1}});
    CHECK(split_lines("a\nb").size() == 2);
    CHECK(split_lines("a\n\n").size() == 2);
    CHECK(split_lines("").empty());
}

TEST_CASE("the difference turns the old text into the new one, for any texts") {
    std::mt19937 dice(7);
    for (int round = 0; round < 3000; ++round) {
        const int kinds = 1 + static_cast<int>(dice() % 30);
        const std::string before_text = random_text(dice, static_cast<int>(dice() % 40), kinds);
        const std::string now_text = round % 2 ? random_text(dice, static_cast<int>(dice() % 40), kinds) : with_changes(dice, before_text, 1 + static_cast<int>(dice() % 6));
        const auto before = split_lines(before_text);
        const auto now = split_lines(now_text);
        const auto blocks = line_difference(before, now, round % 5 ? 25'000'000 : static_cast<std::int64_t>(dice() % 300));
        REQUIRE(apply(before, now, blocks) == now_text);
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            REQUIRE(blocks[i].removed + blocks[i].added > 0);
            if (i > 0) REQUIRE(blocks[i].before > blocks[i - 1].before + blocks[i - 1].removed);
            if (i > 0) REQUIRE(blocks[i].now > blocks[i - 1].now + blocks[i - 1].added);
        }
    }
}

TEST_CASE("few changes give a small difference") {
    std::mt19937 dice(11);
    for (int round = 0; round < 200; ++round) {
        const std::string before = random_text(dice, 200, 500);
        const int changes = 1 + static_cast<int>(dice() % 5);
        CHECK(changed_lines(compare(before, with_changes(dice, before, changes))) <= 2 * changes + 6);
    }
}

TEST_CASE("an added function starts at its first line, not at the end of the one before") {
    const std::string before = "void a() {\n    one();\n}\n\nvoid c() {\n    three();\n}\n";
    const std::string now = "void a() {\n    one();\n}\n\nvoid b() {\n    two();\n}\n\nvoid c() {\n    three();\n}\n";
    CHECK(shown(before, now) == " void a() {\n     one();\n }\n \n+void b() {\n+    two();\n+}\n+\n void c() {\n     three();\n }\n");
}

TEST_CASE("an added method in Python starts at its def") {
    const std::string before = "class A:\n    def a(self):\n        return 1\n\n    def c(self):\n        return 1\n";
    const std::string now = "class A:\n    def a(self):\n        return 1\n\n    def b(self):\n        return 1\n\n    def c(self):\n        return 1\n";
    CHECK(shown(before, now) == " class A:\n     def a(self):\n         return 1\n \n+    def b(self):\n+        return 1\n+\n     def c(self):\n         return 1\n");
}

TEST_CASE("a removed block and its twin side by side stay one block") {
    CHECK(compare("x\n", "a\nx\na\nx\n").size() == 1);
    CHECK(compare("a\nx\na\nx\n", "x\n").size() == 1);
}

TEST_CASE("two additions with the same lines between them become one") {
    CHECK(compare("a\nb\nz\n", "a\nb\na\nb\nc\nz\n") == std::vector<Block>{{2, 0, 2, 3}});
}

TEST_CASE("the sample of the drawing reads as drawn") {
    const std::string before = "def with_tax(price):\n    \"\"\"Price with tax, in cents.\"\"\"\n    return int(price * (1 + rate))\n\n\ndef label(price):\n    return str(price / 100) + \" E\"\n";
    const std::string now = "def with_tax(price):\n    \"\"\"Price with tax, in cents.\"\"\"\n    return round(price * (1 + rate))\n\n\ndef label(price):\n    euros, cents = divmod(price, 100)\n    return f\"{euros},{cents:02d} E\"\n";
    CHECK(compare(before, now) == std::vector<Block>{{2, 1, 2, 1}, {6, 1, 6, 2}});
}

TEST_CASE("fifty thousand lines take a moment, whatever is in them") {
    std::mt19937 dice(3);
    const auto seconds = [](const std::string& before, const std::string& now) {
        const WorkTime time;
        const auto a = split_lines(before);
        const auto b = split_lines(now);
        const auto blocks = line_difference(a, b);
        const double out = time.seconds();
        CHECK(apply(a, b, blocks) == now);
        return out;
    };
    const std::string plain = random_text(dice, 50'000, 1'000'000);
    const std::string repeating = random_text(dice, 50'000, 20);
    const double few = seconds(plain, with_changes(dice, plain, 500));
    const double many = seconds(plain, with_changes(dice, plain, 40'000));
    const double other = seconds(plain, random_text(dice, 50'000, 1'000'000));
    const double worst = seconds(repeating, random_text(dice, 50'000, 20));
    MESSAGE("few ", few, ", many ", many, ", another text ", other, ", worst ", worst);
    CHECK(few < 1);
    CHECK(many < 1);
    CHECK(other < 1);
    CHECK(worst < 2);
}
