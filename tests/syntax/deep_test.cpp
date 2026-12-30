// A prepared file can be nested as deep as somebody likes, and its words can be
// as long. tree-sitter has 1,024 bytes for what a parser remembers from one
// word to the next. Some wrote on behind them, into memory that is not theirs
// (cmake/parsers). tree-sitter looks at the length and stops the program when it
// is too long, in every build but the one that is packed for people.
#include "syntax/grammar.hpp"
#include "syntax/language.hpp"
#include "syntax/samples.hpp"
#include "syntax/tree.hpp"
#include "syntax/work.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <string>
#include <string_view>
#include <vector>

using namespace guoi;

namespace {

// What a parser remembers of one step takes two bytes or more in all of them.
constexpr int kDeep = 600;
constexpr std::size_t kMostStairs = 4;

// One for each way a parser keeps count: brackets, tags, code in texts, quotes
// and lists in documents, texts that begin on the next line.
constexpr auto kOpenings = std::to_array<std::string_view>(
    {"(", "[", "{", "<a>", "#[", "\"${", "$\"{", "f\"{", "\"#{", "$(", "> ", "- ", "<<A\n", "<<<A\n"});
// These begin a word that has to be the same again at the other end.
constexpr auto kInFront = std::to_array<std::string_view>({"<<", "<<<", "<", "$", "{", "R\"", "r#", "```", "[="});

std::string times(int count, std::string_view piece) {
    std::string out;
    for (int i = 0; i < count; ++i) out += piece;
    return out;
}

std::size_t indentation(std::string_view line) { return std::min(line.find_first_not_of(" \t"), line.size()); }

// Lines of the sample that open a block without a bracket. Each of them again
// and again, always one step deeper, and a text at the bottom.
std::vector<std::string> stairs(const std::string& sample) {
    std::vector<std::string> out;
    std::string_view rest = sample;
    std::string_view above;
    while (!rest.empty() && out.size() < kMostStairs) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
        const bool is_deeper = !above.empty() && !line.empty() && indentation(line) > indentation(above);
        if (is_deeper && std::string_view("([{,").find(above.back()) == std::string_view::npos) {
            std::string& text = out.emplace_back();
            for (int i = 0; i < kDeep; ++i) text += std::string(static_cast<std::size_t>(i), ' ') + std::string(above.substr(indentation(above))) + "\n";
            text += std::string(kDeep, ' ') + "\"a\"\n";
        }
        above = line;
    }
    return out;
}

std::vector<std::string> deep_files() {
    std::vector<std::string> out;
    for (const std::string_view opening : kOpenings) out.push_back(times(kDeep, opening));
    const std::string long_word(3000, 'a');
    for (const std::string_view sign : kInFront) out.push_back(std::string(sign) + long_word + "\nb\n" + long_word + "\n");
    return out;
}

// Files like these can take long, but what matters comes while the parser goes
// through them for the first time.
void read(const syntax::Grammar& grammar, const std::string& file, std::chrono::milliseconds most) {
    const syntax::Parser parser = syntax::new_parser(grammar.language);
    (void)syntax::parse(parser.get(), text::Text(file), nullptr, syntax::after_work(most));
}

} // namespace

TEST_CASE("no parser writes where it must not, however deep a file is nested and however long its words are") {
    using std::chrono::milliseconds;
    const std::vector<std::string> files = deep_files();
    for (const test::Sample& sample : test::samples()) {
        const syntax::Language& language = syntax::language_by_id(sample.language);
        if (language.parser.empty()) continue;
        CAPTURE(sample.language);
        const auto grammar = syntax::grammar(language.parser);
        REQUIRE(grammar);
        for (const std::string& file : stairs(sample.text)) read(*grammar, file, milliseconds(20));
        for (const std::string& file : files) read(*grammar, file, milliseconds(3));
    }
}

// tree-sitter collected every way to read these brackets before it chose one:
// about two seconds and more than half a gigabyte for this file of 4 KB, and
// four times as much for one twice as long (cmake/tree-sitter.patch).
TEST_CASE("a line full of open brackets is little work") {
    const auto grammar = syntax::grammar("rust");
    REQUIRE(grammar);
    const syntax::Parser parser = syntax::new_parser(grammar->language);
    const text::Text file("fn main() {}\n" + times(1500, "%w("));
    const double begun = test::milliseconds_of(CLOCK_THREAD_CPUTIME_ID);
    CHECK(syntax::parse(parser.get(), file, nullptr, [] { return false; }));
    CHECK(test::milliseconds_of(CLOCK_THREAD_CPUTIME_ID) - begun < 400 * test::kSlower);
}
