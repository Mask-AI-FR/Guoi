// Where a parser can make nothing of what is written, as in every line somebody
// is still typing, the colours come from the words and signs alone. They must be
// the ones the parser gives a moment later, else the line flickers.
#include "syntax/open_file.hpp"
#include "syntax/scanner.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string_view>

using namespace guoi;
using syntax::Kind;

namespace {

Kind guess(std::string_view language, std::string_view line, std::string_view word) {
    const auto at = static_cast<int>(line.find(word));
    for (const syntax::Span& span : syntax::scan(syntax::language_by_id(language), line)) {
        if (span.from <= at && at < span.to) return span.kind;
    }
    return Kind::plain;
}

} // namespace

TEST_CASE("a word the parser cannot place looks like what it mostly is in its language") {
    CHECK(guess("go", "func total(err error) uint64 {", "error") == Kind::type);
    CHECK(guess("go", "n := len(items)", "len") == Kind::function);
    CHECK(guess("go", "n := item.Price", "Price") == Kind::plain);
    CHECK(guess("java", "Order order = new Order(1);", "Order(1)") == Kind::type);
    CHECK(guess("python", "@app.get(\"/\")", "@app.get") == Kind::decorator);
    CHECK(guess("python", "print(str(MAX_COUNT))", "print") == Kind::function);
    CHECK(guess("python", "print(str(MAX_COUNT))", "str") == Kind::type);
    CHECK(guess("python", "print(str(MAX_COUNT))", "MAX_COUNT") == Kind::constant);
    CHECK(guess("css", ".shop { color: red !important; }", "color") == Kind::plain);
    CHECK(guess("css", ".shop { color: red !important; }", "!important") == Kind::keyword);
}

TEST_CASE("in C and what came from it, a big letter in front of brackets makes no type") {
    constexpr std::string_view kLine = "HRESULT Order(uint8_t count, std::string name);";
    CHECK(guess("cpp", kLine, "Order") == Kind::function);
    CHECK(guess("cpp", kLine, "uint8_t") == Kind::type);
    CHECK(guess("cpp", kLine, "string") == Kind::type);
    CHECK(guess("cpp", "#include \"order.hpp\"", "#include") == Kind::keyword);
    CHECK(guess("cpp", "return nullptr;", "nullptr") == Kind::constant);
}

TEST_CASE("words that are only offered while typing are among the keywords") {
    for (const auto& [language, word] : {std::pair{"python", "print"}, std::pair{"python", "str"}, std::pair{"css", "align-items"}, std::pair{"go", "error"}}) {
        CAPTURE(word);
        CHECK(std::ranges::count(syntax::language_by_id(language).keywords, word) == 1);
    }
}
