#include "lsp/doc_comment.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <string>

using namespace guoi;
using namespace guoi::lsp;

namespace {

std::string in_cpp(const std::string& markdown) { return readable_comment(markdown, syntax::language_by_id("cpp")); }

} // namespace

TEST_CASE("commands of a comment become what a person would write") {
    CHECK(in_cpp("@brief Sort a sequence.  \n@ingroup sorting  \n@param \\__first An iterator.  \n@param \\__last Another.\n\nIn ascending order.") ==
          "Sort a sequence.  \n- `__first` An iterator.\n- `__last` Another.\n\nIn ascending order.");
    CHECK(in_cpp("What it costs.  \n\\\\param extra what comes on top  \n\\\\return the whole") == "What it costs.  \n- `extra` what comes on top\n\nReturns: the whole  ");
    CHECK(in_cpp("\\brief One.\n\\throws std::bad\\_alloc when full\n\\note Slow.") == "One.  \nThrows: std::bad\\_alloc when full  \nNote: Slow.  ");
}

TEST_CASE("an argument may say its direction, and go on in the next line") {
    CHECK(in_cpp("@param[in,out] text the words  \n  that are read\n@param\\[out\\] end where\n\nMore.") == "- `text` the words\nthat are read\n- `end` where\n\nMore.");
}

TEST_CASE("a sentence that only needed another line is put together again") {
    CHECK(in_cpp("Sorts the elements in the given range in ascending order,  \nso that no element is smaller than the one before it.  \nSlow.") ==
          "Sorts the elements in the given range in ascending order,\nso that no element is smaller than the one before it.  \nSlow.");
    // Short lines and lists were meant to stand below each other.
    for (const std::string words : {"width, in cells  \nheight, in lines", "What a card of the small bakery on the corner can hold  \n- bread  \n- milk", "What a card of the small bakery on the corner can hold  \n1. bread"}) {
        CAPTURE(words);
        CHECK(in_cpp(words) == words);
    }
}

TEST_CASE("commands inside a line mark a word") {
    CHECK(in_cpp("With @c push_front, @p n and (@a x). See @ref cost(), \\e never.") == "With `push_front`, `n` and (`x`). See `cost()`, *never*.");
    CHECK(in_cpp("The end of the %vector, %d of %lld or 5% more.") == "The end of the vector, %d of %lld or 5% more.");
    CHECK(in_cpp("A \\<a href=\"tables.html#65\">container\\</a>, \\<T> and `@c x`.") == "A container, \\<T> and `@c x`.");
}

TEST_CASE("an example is shown as code") {
    CHECK(in_cpp("Use it so:  \n@code{.cpp}  \nstd::vector\\<int> a\\_b;  \n  a\\_b.push(1);  \n@endcode  \nand no other way.") ==
          "Use it so:  \n```\nstd::vector<int> a_b;\n  a_b.push(1);\n```\nand no other way.");
    CHECK(in_cpp("@code\nint a;") == "```\nint a;\n```"); // never closed
}

TEST_CASE("what is no command stays as it is") {
    for (const std::string words : {"me@example.com", "@unknown thing", "C:\\\\code", "a\\*b", "```cpp\n@param x\n```", "50 % of it", "@", "\\"}) {
        CAPTURE(words);
        CHECK(in_cpp(words) == words);
    }
    const std::string python = "@param x\n\\\\b is the edge of a word, %vector";
    CHECK(readable_comment(python, syntax::language_by_id("python")) == python);
}

TEST_CASE("a comment full of open signs takes no time") {
    std::string much;
    for (int i = 0; i < 8000; ++i) much += "\\<a @c `%";
    const auto start = std::chrono::steady_clock::now();
    CHECK_FALSE(in_cpp(much).empty());
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(1));
}
