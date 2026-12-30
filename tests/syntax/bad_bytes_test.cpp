#include "support/bad_bytes.hpp"
#include "syntax/grammar.hpp"
#include "syntax/language.hpp"
#include "syntax/pattern.hpp"
#include "syntax/query_source.hpp"
#include "syntax/samples.hpp"
#include "syntax/tree.hpp"
#include "text/encoding.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <string>

using namespace guoi;

namespace {

// Nothing when it takes long, which is no mistake here: the app waits in the background.
syntax::Tree read(const TSLanguage* language, const text::Text& file, const TSTree* old) {
    const syntax::Parser parser = syntax::new_parser(language);
    return syntax::parse(parser.get(), file, old, syntax::after_work(std::chrono::milliseconds(20)));
}

// Signs that begin or end something in many languages.
const std::vector<std::string> kSigns = {"\n", "  ", "\t", "(", ")", "{", "}", "[", "]", "<", "</", "/>", "\"", "'", "`", "\"\"\"", "'''", "/*", "*/", "//", "#", "--", "\\", "\\\n", "${", "$(", "#{",
                                         "{{", "}}", "{%", "%}", "[[", "]]", "[=[", "r#\"", "R\"a(", "<<EOF\n", "EOF\n", "<!--", "-->", "<script>", "</script>", "---\n", "|\n", ">\n", "- ", "```\n", "=> ", ":", ";", "end\n"};

} // namespace

TEST_CASE("no parser is brought down by a spoiled file, nor by a change in it") {
    for (const test::Sample& sample : test::samples()) {
        const syntax::Language& language = syntax::language_by_id(sample.language);
        if (language.parser.empty()) continue;
        CAPTURE(sample.language);
        const auto grammar = syntax::grammar(language.parser);
        REQUIRE(grammar);
        test::with_bad_bytes({.examples = {sample.text}, .pieces = kSigns, .rounds = 8}, [&grammar](std::string_view bytes, test::Chance& chance) {
            const text::Text before = text::from_bytes(bytes).text;
            const syntax::Tree tree = read(grammar->language, before, nullptr);
            if (!tree) return;
            // What did not change is not read again: the parser starts in the middle, with what it remembered there.
            const std::size_t at = before.offset(before.position(chance() % (before.size() + 1)));
            const std::size_t end = before.offset(before.position(at + chance() % 40));
            const auto [now, change] = before.apply({at, end - at, kSigns[chance() % kSigns.size()]});
            const TSInputEdit edit = syntax::edit_of(change);
            ts_tree_edit(tree.get(), &edit);
            (void)read(grammar->language, now, tree.get());
        });
    }
}

TEST_CASE("a pattern of a colour question is refused, or answers soon") {
    const test::BadBytes from{.examples = {"^[A-Z][a-z_]*$\nHello", "(a|b)+c?.{2,3}\\d\\w\\s\\b\nabcab12 x", "^%u[%w_]*%-?\nHi-", "[^a-z]\\.(x|y)*?\nA.xy"},
                              .pieces = {"(", ")", "|", "*", "+", "?", "{2,3}", "{,}", "{999}", "[", "]", "[^", "\\", "%", "%b()", "%f[a]", "^", "$", ".", "(a|b)*", "(((("},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        const std::size_t cut = std::min(bytes.find('\n'), bytes.size());
        const std::string_view source = bytes.substr(0, cut), text = bytes.substr(std::min(cut + 1, bytes.size()));
        if (const auto pattern = syntax::Pattern::regular(source)) (void)pattern->fits(text);
        if (const auto pattern = syntax::Pattern::lua(source)) (void)pattern->fits(text);
    });
}

TEST_CASE("the pieces of a spoiled colour file stay inside it") {
    const test::BadBytes from{.examples = {"(call function: (identifier) @function (#match? @function \"^a\"))\n; words\n[\"if\" \"else\"] @keyword\n(x (y)? @z)+\n",
                                           "((a) @b (#set! \"x\" \"y\\\"z\"))"},
                              .pieces = {"(", ")", "[", "]", "\"", "\\\"", ";", "\n", "@", "#", "?", "*", "+"},
                              .rounds = 2000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        for (const auto& [start, end] : syntax::patterns_of(bytes)) CHECK((start <= end && end <= bytes.size()));
        if (const auto around = syntax::pattern_around(bytes, chance() % (bytes.size() + 1))) CHECK((around->first <= around->second && around->second <= bytes.size()));
        (void)syntax::with_groups_checked(bytes, [](std::string_view name) { return name.size() % 2 == 0; });
    });
}
