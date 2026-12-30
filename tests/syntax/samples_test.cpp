// What every language has to do, tried with one short file each.
#include "syntax/open_file.hpp"
#include "syntax/grammar.hpp"
#include "syntax/reader.hpp"
#include "syntax/samples.hpp"

#include <doctest/doctest.h>

#include <array>
#include <deque>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace guoi;
using File = test::OpenFile;

namespace {

// These have no parser of their own and take the one of a language that is
// nearly the same. It stumbles over a word or two, which costs nothing else.
constexpr auto kBorrowed = std::to_array<std::string_view>({"cuda", "metal", "opencl"});

bool borrowed(const std::string& language) { return std::ranges::find(kBorrowed, language) != kBorrowed.end(); }

// Each fold is one of its own and lies inside the one around it.
std::string wrong_fold(const File& file) {
    std::vector<int> around;
    int before = -1;
    for (const syntax::Fold& fold : file.colours.folds()) {
        const std::string name = std::to_string(fold.first_line + 1) + "-" + std::to_string(fold.last_line + 1);
        if (fold.first_line <= before || fold.last_line <= fold.first_line || fold.last_line >= file.text.line_count()) return name;
        before = fold.first_line;
        while (!around.empty() && around.back() < fold.first_line) around.pop_back();
        if (!around.empty() && around.back() < fold.last_line) return name;
        around.push_back(fold.last_line);
    }
    return "";
}

std::string wrong_symbol(const File& file) {
    int before = 0;
    for (const syntax::Symbol& symbol : file.colours.symbols()) {
        const bool in_order = symbol.first_line >= before && symbol.last_line >= symbol.first_line && symbol.last_line < file.text.line_count();
        const auto start = file.text.offset(symbol.name_range.start);
        const auto end = file.text.offset(symbol.name_range.end);
        if (!in_order || symbol.name.empty() || start >= end) return symbol.name + " in line " + std::to_string(symbol.first_line + 1);
        before = symbol.first_line;
    }
    return "";
}

} // namespace

TEST_CASE("every language has a sample, and its name or first line says which language it is") {
    const std::vector<test::Sample> all = test::samples();
    for (const syntax::Language& language : syntax::languages()) {
        if (language.id == "plaintext") continue;
        CAPTURE(language.id);
        CHECK(std::ranges::count(all, language.id, &test::Sample::language) == 1);
    }
    for (const test::Sample& sample : all) {
        CAPTURE(sample.file_name);
        CHECK(syntax::language_for(sample.file_name, sample.text.substr(0, sample.text.find('\n'))).id == sample.language);
    }
}

TEST_CASE("every language has colours, and folds and functions that fit the text") {
    std::deque<File> files; // open at the same time, so that the parsers load side by side
    const std::vector<test::Sample> all = test::samples();
    for (const test::Sample& sample : all) files.emplace_back(sample.language, sample.text);
    platform::settle();
    for (std::size_t i = 0; i < all.size(); ++i) {
        const File& file = files[i];
        CAPTURE(all[i].language);
        std::set<syntax::Kind> kinds;
        for (int line = 0; line < file.text.line_count(); ++line) {
            for (const syntax::Span& span : file.colours.line(line)) kinds.insert(span.kind);
        }
        // A table between tabs holds only plain words, numbers and "true".
        const bool simple = file.colours.language().parser.empty() || all[i].language == "tsv";
        CHECK(kinds.size() >= (simple ? 1 : 3));
        CHECK(wrong_fold(file) == "");
        CHECK(wrong_symbol(file) == "");
    }
}

TEST_CASE("every parser is there and understands its sample and all questions about it") {
    for (const test::Sample& sample : test::samples()) {
        const syntax::Language& language = syntax::language_by_id(sample.language);
        if (language.parser.empty()) continue;
        CAPTURE(sample.language);
        const auto grammar = syntax::grammar(language.parser);
        REQUIRE(grammar);
        for (const syntax::Query* query : {&grammar->colours, &grammar->embedded, &grammar->whole, &grammar->symbols()}) {
            const std::string refused = query->left_out().empty() ? "" : query->left_out().front();
            CHECK(refused == "");
        }
        syntax::Reader reader(language);
        REQUIRE(reader.read(text::Text(sample.text)));
        const syntax::Tree tree = reader.tree();
        REQUIRE(tree);
        CHECK(ts_node_has_error(ts_tree_root_node(tree.get())) == borrowed(sample.language));
    }
}

// In the middle of an edit, code is broken, and how a parser sees broken code
// depends on what stood there before. When the code is right again, the
// colours have to be too.
TEST_CASE("every language is right again after wild edits were taken back") {
    constexpr auto kPieces = std::to_array<std::string_view>(
        {"é", "€", "😀", "x", " ", "\n", "\"", "'", "(", "}", "/*", "#", "<", "?>", "end\n", "\t1", "\\", "```\n", "<script>", "${"});
    std::mt19937 random(11);
    const auto below = [&](std::size_t end) { return std::uniform_int_distribution<std::size_t>(0, end - 1)(random); };
    for (const test::Sample& sample : test::samples()) {
        File file(sample.language, sample.text);
        platform::settle();
        std::vector<text::Edit> back;
        for (int i = 0; i < 8; ++i) {
            // A place between two whole letters: the editor never cuts one in two.
            std::size_t at = below(file.text.size() + 1);
            while (at < file.text.size() && (static_cast<unsigned char>(file.text.slice(at, at + 1)[0]) & 0xC0) == 0x80) ++at;
            const std::string_view piece = kPieces[below(kPieces.size())];
            back.push_back({at, piece.size(), ""});
            file.edit(at, 0, piece);
            if (i % 2 == 0) platform::settle();
        }
        CAPTURE(sample.language);
        CAPTURE(file.text.str());
        CHECK(wrong_fold(file) == "");
        CHECK(wrong_symbol(file) == "");
        while (!back.empty()) {
            file.edit(back.back().at, back.back().removed, "");
            back.pop_back();
            if (back.size() % 3 == 0) platform::settle();
        }
        const test::Coloured live = test::visible(file.all(), file.text);
        const test::Coloured fresh = test::visible(syntax::colour(file.colours.language(), file.text), file.text);
        CHECK(test::first_difference(live, fresh) == "");
    }
}

TEST_CASE("a zero byte or half a letter in any language holds nothing up") {
    for (const test::Sample& sample : test::samples()) {
        const std::string start = sample.text.substr(0, sample.text.size() / 2);
        File file(sample.language, start + std::string(1, '\0') + "\n" + sample.text);
        platform::settle();
        CHECK(syntax::colour(file.colours.language(), file.text).size() == static_cast<std::size_t>(file.text.line_count()));
    }
}
