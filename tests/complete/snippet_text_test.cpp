#include "complete/snippet_text.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi::complete;

TEST_CASE("places keep their number and their words") {
    CHECK(simple_snippet("for ${1:item} in $2:\n\t$0") == "for ${1:item} in $2:\n\t$0");
    CHECK(simple_snippet("print(${1})") == "print($1)");
    CHECK(simple_snippet("") == "");
}

TEST_CASE("what language servers write becomes the simple form") {
    CHECK(simple_snippet("${1|public,private|} int") == "${1:public} int");
    CHECK(simple_snippet("${1|a\\,b,c|}") == "${1:a,b}");
    CHECK(simple_snippet("call(${1:first ${2:second} $3})") == "call(${1:first second })");
    CHECK(simple_snippet("${1/(.*)/${1:/upcase}/}!") == "$1!");
    CHECK(simple_snippet("class ${TM_FILENAME_BASE} {}", {"Order.java", ""}) == "class Order {\\}");
    CHECK(simple_snippet("${UNKNOWN:words} $CLIPBOARD.") == "words .");
    CHECK(simple_snippet("$TM_FILENAME", {"a$b.php", ""}) == "a\\$b.php");
}

TEST_CASE("signs that mean nothing stay as they are") {
    CHECK(simple_snippet("cost: 5$ \\$1 \\\\ }") == "cost: 5\\$ \\$1 \\\\ \\}");
    CHECK(as_snippet("${a} \\ $1") == "\\${a\\} \\\\ \\$1");
    CHECK(without_places(as_snippet("${a} \\ $1")) == "${a} \\ $1");
}

TEST_CASE("broken snippets do no harm") {
    for (const char* broken : {"${", "${1", "${1:", "${1:a", "${1|", "${1|a", "${1/", "${1/a/b", "$", "\\", "${}", "${1:${2:${3:"}) {
        CAPTURE(broken);
        CHECK(simple_snippet(broken).size() < 20);
    }
    CHECK(simple_snippet(std::string(20'000, '$')).size() == 40'000);
    std::string deep;
    for (int i = 0; i < 5'000; ++i) deep += "${1:";
    CHECK_FALSE(simple_snippet(deep).empty());
}

TEST_CASE("the text a snippet puts into the file") {
    CHECK(without_places("for ${1:item} in ${2:items}:\n\t$0") == "for item in items:\n\t");
    CHECK(without_places("f($1) \\{ \\}") == "f() { }");
}
