#include "project/patterns.hpp"
#include "support/bad_bytes.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using namespace guoi;

TEST_CASE("no .gitignore ends the app or keeps it busy") {
    const test::BadBytes from{.examples = {"build/a.log\n*.log\n!keep.log\n/build/\ndoc/**/x\n# words\n\\#b\na\\ \n[a-z]*.o\n**/node_modules\n",
                                           "a/b/c\n**/b/**\na/*/c\n[[:alpha:]]b\n[]a]\n[!]a]x\n\\"},
                              .pieces = {"**", "**/", "/**", "[", "]", "[!", "[^", "[[:alpha:]]", "[[:", "\\", "!", "/", "?", "*", " ", "a*a*a*a*a*a*"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        const std::size_t cut = std::min(bytes.find('\n'), bytes.size());
        const std::string path(bytes.substr(0, std::min<std::size_t>(cut, 4000))); // as long as a path can be
        const project::Patterns patterns(bytes.substr(std::min(cut + 1, bytes.size())));
        (void)patterns.decide(path, true);
        (void)patterns.decide("src/deep/er/" + path + "/x.log", false);
    });
}
