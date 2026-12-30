// A language server changes files nobody has open.
#include "platform/files.hpp"
#include "window/edit_on_disk.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;
using guoi::text::Range;

TEST_CASE("words for the same place in a closed file stay in the order the server told") {
    const test::TemporaryFolder folder;
    const std::string file = folder.write("shop.py", "price = 3\nprint(price)\n");
    const Range top{{0, 0}, {0, 0}};
    const auto done = window::edit_on_disk({{file, {{top, "import os\n"}, {top, "import re\n"}, {Range{{0, 0}, {0, 5}}, "cost"}, {Range{{1, 6}, {1, 11}}, "cost"}}}});
    CHECK(done.changed == 1);
    CHECK(folder.read("shop.py") == "import os\nimport re\ncost = 3\nprint(cost)\n");
}

TEST_CASE("a closed file keeps its line endings and its encoding, or stays as it is") {
    const test::TemporaryFolder folder;
    const std::string old = folder.write("old.txt", "caf\xE9\r\ntea\r\n");
    const Range tea{{1, 0}, {1, 3}};
    CHECK(window::edit_on_disk({{old, {{tea, "cr\xC3\xA8me\nmilk"}}}}).changed == 1);
    CHECK(folder.read("old.txt") == "caf\xE9\r\ncr\xE8me\r\nmilk\r\n");
    const auto done = window::edit_on_disk({{old, {{tea, "\xE8\x8C\xB6"}}}}); // a sign this encoding does not have
    CHECK(done.changed == 0);
    CHECK(done.failed == std::vector<std::string>{"old.txt"});
    CHECK(folder.read("old.txt") == "caf\xE9\r\ncr\xE8me\r\nmilk\r\n");
}
