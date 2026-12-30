// Icon fonts have their signs far behind the letters people write with, and the
// flags of some countries are made of signs further out still. Three parsers
// looked every letter up in a table that ends at 255. So far behind it the
// memory does not even belong to the program, and looking there ends it: a
// shell script with "{" and such a sign was enough (cmake/parsers/bash.patch).
#include "syntax/grammar.hpp"
#include "syntax/language.hpp"
#include "syntax/samples.hpp"
#include "syntax/tree.hpp"
#include "syntax/work.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace guoi;

namespace {

// The last letter there is, a sign of an icon font, a rocket and a part of a
// flag. What lies behind the table is different in every build, so one distance
// is not enough.
constexpr auto kFarLetters = std::to_array<std::string_view>({"\U0010FFFD", "\U000F02A2", "\U0001F680", "\U000E0067"});

// Signs that make a parser look at the next letter more closely.
constexpr auto kOpenings = std::to_array<std::string_view>(
    {"", "{", "{{", "{1..", "${", "$(", "$", "(", "[", "\"", "'", "`", "<", "</", "<<", "#", "%", "%{", "@", "\\", "&", "*", "-", ":", "=", "|", "/", "0", "1.", "r#", "R\""});

// The checkers would only say the same again, many times slower.
constexpr std::size_t kStep = test::kSlower > 1 ? kFarLetters.size() : 1;

bool is_read(const syntax::Grammar& grammar, const std::string& file) {
    const syntax::Parser parser = syntax::new_parser(grammar.language);
    return syntax::parse(parser.get(), text::Text(file), nullptr, syntax::after_work(syntax::kPatience)) != nullptr;
}

// Where the first word of each line begins.
std::vector<std::size_t> first_words(const std::string& text) {
    std::vector<std::size_t> out;
    for (std::size_t at = 0; at < text.size(); at = std::min(text.find('\n', at), text.size() - 1) + 1) {
        out.push_back(std::min(text.find_first_not_of(" \t", at), text.size()));
    }
    return out;
}

} // namespace

TEST_CASE("a letter from the far end of Unicode ends no parser, wherever it stands") {
    for (const test::Sample& sample : test::samples()) {
        const syntax::Language& language = syntax::language_by_id(sample.language);
        if (language.parser.empty()) continue;
        CAPTURE(sample.language);
        const auto grammar = syntax::grammar(language.parser);
        REQUIRE(grammar);
        for (std::size_t i = 0; i < kFarLetters.size(); i += kStep) {
            const std::string letter(kFarLetters[i]);
            CHECK(is_read(*grammar, letter + " := 1\n"));
            for (const std::string_view opening : kOpenings) CHECK(is_read(*grammar, "a " + std::string(opening) + letter + ",b}\n"));
        }
        const std::vector<std::size_t> places = first_words(sample.text);
        for (std::size_t i = 0; i < places.size(); i += test::kSlower) {
            std::string text = sample.text;
            text.insert(places[i], kFarLetters[i % kFarLetters.size()]);
            CHECK(is_read(*grammar, text));
        }
    }
}
