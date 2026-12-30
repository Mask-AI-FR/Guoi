#include "complete/snippet_text.hpp"
#include "complete/words.hpp"
#include "support/bad_bytes.hpp"
#include "text/encoding.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <string>

using namespace guoi;

TEST_CASE("a snippet that makes no sense stays as text") {
    const test::BadBytes from{.examples = {"for ${1:item} in ${2:list}:\n\t${0:pass}",
                                           "${1|one,two\\,three|} ${TM_FILENAME/(.*)\\.py/${1:/upcase}/g} $TM_SELECTED_TEXT ${3:${4:deep}} \\$5 $", "${1:a}${1}$1"},
                              .pieces = {"$", "${", "}", "${1:", "$0", "${1|", "|}", ",", "\\", "/", "${TM_FILENAME", "${x:-", ":", "${1:${2:${3:", "$99999999999"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        const std::string simple = complete::simple_snippet(bytes, {"orders.py", "chosen ${1:x}"});
        (void)complete::without_places(simple);
        (void)complete::without_places(bytes);
        CHECK(complete::without_places(complete::as_snippet(bytes)) == bytes);
    });
}

TEST_CASE("the word at a place is found in any text") {
    const test::BadBytes from{.examples = {"def total(orders):\n    return sum(orders)\n", "a-b $c _d \xC3\xA9t\xC3\xA9\n", "font-size: 12px;"},
                              .pieces = {"-", "$", "_", "\xC3\xA9", "\n"},
                              .rounds = 1500};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        const text::Text text = text::from_bytes(bytes).text;
        const text::Position at = text.position(chance() % (text.size() + 1));
        for (const std::string_view signs : {std::string_view("$"), std::string_view("-"), std::string_view()}) {
            CHECK(complete::name_start(text, at, signs) <= at);
            CHECK(at <= complete::name_end(text, at, signs));
            (void)complete::words_of(text, signs);
            (void)complete::words_near(text, at, signs);
        }
    });
}
