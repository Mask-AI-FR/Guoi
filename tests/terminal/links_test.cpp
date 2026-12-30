#include "terminal/links.hpp"

#include <doctest/doctest.h>

#include <unistd.h>

#include <filesystem>
#include <fstream>

using namespace guoi::terminal;

namespace {

// The link under the first letter of `under`, in words.
std::string link_under(const std::string& text, const std::string& under) {
    const auto found = link_in(text, text.find(under));
    if (!found) return "none";
    const Link& at = found->link;
    if (!at.address.empty()) return at.address;
    return at.file + " " + std::to_string(at.line) + " " + std::to_string(at.column);
}

} // namespace

TEST_CASE("addresses end where the sentence around them goes on") {
    CHECK(link_under("see https://example.org/a, then", "example") == "https://example.org/a");
    CHECK(link_under("(see http://example.org/a_(b)).", "example") == "http://example.org/a_(b)");
    CHECK(link_under("<https://example.org>", "https") == "https://example.org");
    CHECK(link_under("Local: http://localhost:5173/", "5173") == "http://localhost:5173/");
    CHECK(link_under("https://a.org https://b.org/x?y=1&z=2#top.", "b.org") == "https://b.org/x?y=1&z=2#top");
    CHECK(link_under("https:// is not enough", "https") == "https 0 0"); // no such file, so no link
}

TEST_CASE("files with a line, the way compilers and tests write them") {
    CHECK(link_under("src/main.c:3:5: error: x", "main") == "src/main.c 3 5");
    CHECK(link_under("shop/prices.py:12:def cost():", "prices") == "shop/prices.py 12 0");
    CHECK(link_under("shop/prices.py:12:def cost():", "12") == "shop/prices.py 12 0");
    CHECK(link_under("shop/prices.py:12:def cost():", "def") == "def 0 0");
    CHECK(link_under("  --> src/main.rs:12:5", "main") == "src/main.rs 12 5");
    CHECK(link_under("src/a.ts(12,5): error TS2304", "a.ts") == "src/a.ts 12 5");
    CHECK(link_under("    at f (/srv/app/a.js:12:5)", "app") == "/srv/app/a.js 12 5");
    CHECK(link_under("    at file:///srv/app/a.mjs:12:5", "app") == "/srv/app/a.mjs 12 5");
    CHECK(link_under("  File \"my shop/prices.py\", line 12, in cost", "prices") == "my shop/prices.py 12 0");
    CHECK(link_under("  File \"my shop/prices.py\", line 12, in cost", "line") == "my shop/prices.py 12 0");
    CHECK(link_under("  File \"my shop/prices.py\", line 12, in cost", "in cost") == "in 0 0");
    CHECK(link_under("        modified:   shop/prices.py", "shop") == "shop/prices.py 0 0");
    CHECK(link_under("It is in shop/prices.py.", "prices") == "shop/prices.py 0 0");
    CHECK(link_under("--file=shop/prices.py", "prices") == "shop/prices.py 0 0");
    CHECK(link_under("a b", " ") == "none");
    CHECK(link_under("(12)", "12") == "12 0 0");
}

TEST_CASE("a link is found on the screen, also over the end of a row") {
    Screen screen({12, 6});
    screen.feed("see shop/prices.py:12 now\r\n日本/値段.py:3\r\n");
    const PlacedLink wanted{{{}, "shop/prices.py", 12, 0}, {{0, 4}, {1, 9}}};
    CHECK(link_at(screen, {0, 6}) == wanted);
    CHECK(link_at(screen, {1, 2}) == wanted);
    CHECK(link_at(screen, {1, 8}) == wanted);
    CHECK_FALSE(link_at(screen, {1, 9}));
    CHECK_FALSE(link_at(screen, {5, 3}));
    const PlacedLink wide{{{}, "日本/値段.py", 3, 0}, {{3, 0}, {4, 2}}};
    CHECK(link_at(screen, {3, 3}) == wide);
    CHECK(link_at(screen, {4, 1}) == wide);
}

TEST_CASE("only files that are there can be opened") {
    const auto root = std::filesystem::temp_directory_path() / ("guoi-links-test-" + std::to_string(::getpid()));
    std::filesystem::create_directories(root / "shop");
    std::ofstream(root / "shop" / "prices.py") << "x";
    std::ofstream(root / "main.py") << "x";
    const std::string file = (root / "shop" / "prices.py").string();
    CHECK(find_file("prices.py", {(root / "shop").string(), root.string()}) == file);
    CHECK(find_file("shop/prices.py", {(root / "shop").string(), root.string()}) == file);
    CHECK(find_file("./shop/../shop/prices.py", {root.string()}) == file);
    CHECK(find_file("b/shop/prices.py", {root.string()}) == file);
    CHECK(find_file(file, {}) == file);
    CHECK(find_file("shop", {root.string()}).empty()); // a folder
    CHECK(find_file("nothing.py", {"", root.string()}).empty());
    CHECK(find_file("a/", {root.string()}).empty());
    std::filesystem::remove_all(root);
}
