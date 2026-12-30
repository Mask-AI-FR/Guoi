// Searching and replacing in the files of a project.
#include "project/index.hpp"
#include "project/replace.hpp"
#include "project/search_run.hpp"
#include "project/support.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::project;

namespace {

struct Answer {
    std::vector<FileHits> files;
    std::vector<std::string> left_out;
    SearchRun::News last;

    // "shop/orders.py:1:4 shop/orders.py:3:0"
    [[nodiscard]] std::string places() const {
        std::string out;
        for (const FileHits& file : files) {
            for (const Hit& hit : file.hits) {
                out += (out.empty() ? "" : " ") + file.shown + ":" + std::to_string(hit.range.start.line + 1) + ":" + std::to_string(hit.range.start.column);
            }
        }
        return out;
    }
    // To replace all of its matches, or only one of them.
    [[nodiscard]] ReplaceOrder order(const std::string& shown, const text::SearchFor& wanted, const std::string& replacement, int only = -1) const {
        const auto file = std::ranges::find(files, shown, &FileHits::shown);
        REQUIRE(file != files.end());
        ReplaceOrder out;
        out.path = file->path;
        for (int i = 0; i < static_cast<int>(file->hits.size()); ++i) {
            const Hit& hit = file->hits[static_cast<std::size_t>(i)];
            if (only >= 0 && only != i) out.others.push_back(hit.range);
            else out.places.push_back({hit.range, replaced(hit, wanted, replacement), number_of(hit.line)});
        }
        return out;
    }
};

Answer search(const test::Project& project, const text::SearchFor& wanted, const std::string& only_in = "", std::map<std::string, text::Text> open = {}) {
    Index index(project.path.string(), {});
    platform::settle();
    Answer out;
    const auto run = SearchRun::start({wanted, index.root(), index.files(), std::move(open), OnlyIn(only_in, index.root())}, [&](SearchRun::News news) {
        for (FileHits& file : news.files) out.files.push_back(std::move(file));
        news.files.clear();
        for (const std::string& path : news.left_out) out.left_out.push_back(path);
        CHECK_FALSE(out.last.over); // nothing comes after the end
        out.last = std::move(news);
    });
    platform::settle();
    CHECK(out.last.over);
    std::ranges::sort(out.files, {}, &FileHits::place);
    return out;
}

// By all of this program, since it began.
std::size_t bytes_read() {
    std::ifstream numbers("/proc/self/io");
    std::string name; // "rchar:"
    std::size_t bytes = 0;
    numbers >> name >> bytes;
    return bytes;
}

text::SearchFor pattern(const std::string& words) { return {.words = words, .match_case = true, .pattern = true}; }

void replace_all(const Answer& answer, const std::string& shown, const text::SearchFor& wanted, const std::string& replacement) {
    const ReplacePlan plan = plan_replace(answer.order(shown, wanted, replacement), wanted, replacement);
    REQUIRE(plan.trouble.empty());
    CHECK(plan.left.empty());
    REQUIRE(write_plan(plan));
}

} // namespace

TEST_CASE("a search goes through every file that is not ignored") {
    const test::Project project;
    project.write("readme.md", "The price of bread\n");
    project.write("shop/orders.py", "price = 1\n\nprint(price)\n");
    project.write("shop/deep/er/notes.txt", "no line break after the price");
    project.write(".gitignore", "build/\n*.log\n");
    project.write("build/out.txt", "price");
    project.write("run.log", "price");
    project.write("picture.png", std::string("price\0\1\2", 8));
    const Answer answer = search(project, {"PRICE"});
    CHECK(answer.last.end == SearchRun::End::all_done);
    CHECK(answer.last.part == 1.0f);
    // In the order of the tree: folders first.
    CHECK(answer.places() == "shop/deep/er/notes.txt:1:24 shop/orders.py:1:0 shop/orders.py:3:6 readme.md:1:4");
}

TEST_CASE("a search can be kept to some files") {
    const test::Project project;
    project.write("shop/orders.py", "price\n");
    project.write("shop/orders.txt", "price\n");
    project.write("web/cart.py", "price\n");
    CHECK(search(project, {"price"}, "*.py").places() == "shop/orders.py:1:0 web/cart.py:1:0");
    CHECK(search(project, {"price"}, "shop/").places() == "shop/orders.py:1:0 shop/orders.txt:1:0");
}

TEST_CASE("text that is changed in the window is searched as it is on the screen") {
    const test::Project project;
    const std::string path = project.write("orders.py", "old words\n");
    const std::map<std::string, text::Text> open = {{path, text::Text("new words\nand new ones\n")}};
    CHECK(search(project, {"new"}, "", open).places() == "orders.py:1:0 orders.py:2:4");
    CHECK(search(project, {"old"}, "", open).places().empty());
}

TEST_CASE("a file over 10 MB is left out, and named when it holds text") {
    const test::Project project;
    project.write("big.csv", "price;" + std::string(11 * 1024 * 1024, 'x'));
    project.write("film.mp4", std::string(11 * 1024 * 1024, '\0'));
    project.write("middle.csv", std::string(2 * 1024 * 1024, 'x') + "price");
    const Answer answer = search(project, {"price"});
    CHECK(answer.places() == "middle.csv:1:2097152");
    CHECK(answer.left_out == std::vector<std::string>{project.full("big.csv")});
}

TEST_CASE("a big picture is not read to its end, and big text in UTF-16 is found all the same") {
    const test::Project project;
    project.write("picture.png", std::string("\x89PNG\0", 5) + std::string(9 * 1024 * 1024, 'x') + "price");
    // A sign of four bytes lies across the end of what is looked at first.
    std::string wide = "\xFF\xFE";
    for (int i = 0; i < 4094; ++i) wide += std::string("x\0", 2);
    wide += "\x3E\xD8\x50\xDD"; // U+1F950
    for (int i = 0; i < 40'000; ++i) wide += std::string("y\0", 2);
    project.write("wide.txt", wide + std::string("p\0r\0i\0c\0e\0", 10));
    const std::size_t before = bytes_read();
    CHECK(search(project, {"price"}).places() == "wide.txt:1:44098");
    CHECK(bytes_read() - before < 1024 * 1024);
}

TEST_CASE("a search with too many matches stops and says so") {
    const test::Project project;
    std::string text;
    for (int i = 0; i < 30'000; ++i) text += "a a\n";
    project.write("one.txt", text);
    project.write("two.txt", text);
    const Answer answer = search(project, {"a"});
    CHECK(answer.last.end == SearchRun::End::too_many);
    std::size_t hits = 0;
    for (const FileHits& file : answer.files) hits += file.hits.size();
    CHECK(hits == SearchRun::kMostHits);
}

TEST_CASE("a pattern that would never end stops the search with a word about it") {
    const test::Project project;
    for (int i = 0; i < 50; ++i) project.write("file" + std::to_string(i), std::string(300, 'x') + "zy\n");
    const auto start = std::chrono::steady_clock::now();
    CHECK(search(project, pattern("(x+x+)+y")).last.end == SearchRun::End::too_hard);
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(3));
    const Answer wrong = search(project, pattern("(x"));
    CHECK(wrong.last.end == SearchRun::End::bad_pattern);
    CHECK_FALSE(wrong.last.trouble.empty());
}

TEST_CASE("one file that is too hard for a pattern does not end the search") {
    const test::Project project;
    const std::string hard = project.write("squeezed.js", std::string(300, 'x') + "zy\n");
    for (int i = 0; i < 50; ++i) project.write("file" + std::to_string(i), "xxy\n");
    const Answer answer = search(project, pattern("(x+x+)+y"));
    CHECK(answer.last.end == SearchRun::End::all_done);
    CHECK(answer.files.size() == 50);
    CHECK(answer.last.given_up == std::vector<std::string>{hard});
}

TEST_CASE("replacing keeps every other byte: encoding, line ends, the end of the file") {
    const test::Project project;
    const std::string windows = "caf\xE9 noir\r\nun caf\xE9\r\nno end";
    const std::string mixed = "one tea\r\ntwo tea\nthree tea";
    const std::string marked = "\xEF\xBB\xBFtea\n\n\n";
    const std::string wide("\xFF\xFEt\0e\0a\0\r\0\n\0", 12);
    project.write("windows.txt", windows);
    project.write("mixed.txt", mixed);
    project.write("marked.txt", marked);
    project.write("wide.txt", wide);

    const text::SearchFor cafe{"café"}, tea{"tea"};
    const Answer coffee = search(project, cafe), drinks = search(project, tea);
    replace_all(coffee, "windows.txt", cafe, "thé");
    CHECK(project.text("windows.txt") == "th\xE9 noir\r\nun th\xE9\r\nno end");
    replace_all(drinks, "mixed.txt", tea, "coffee");
    CHECK(project.text("mixed.txt") == "one coffee\r\ntwo coffee\nthree coffee");
    replace_all(drinks, "marked.txt", tea, "é");
    CHECK(project.text("marked.txt") == "\xEF\xBB\xBFé\n\n\n");
    replace_all(drinks, "wide.txt", tea, "x");
    CHECK(project.text("wide.txt") == std::string("\xFF\xFEx\0\r\0\n\0", 8));
}

TEST_CASE("a pattern puts what its brackets caught into the new text") {
    const test::Project project;
    project.write("orders.py", "total(3, 4)\r\nother\r\ntotal(a, b)\r\n");
    const text::SearchFor wanted = pattern(R"(total\((\w+), (\w+)\))");
    replace_all(search(project, wanted), "orders.py", wanted, R"(sum($2,\n$1))");
    CHECK(project.text("orders.py") == "sum(4,\r\n3)\r\nother\r\nsum(b,\r\na)\r\n");
}

TEST_CASE("only the chosen match is replaced, and the others are found where they are then") {
    const test::Project project;
    project.write("orders.py", "tea tea tea\ntea\n");
    const text::SearchFor tea{"tea"};
    const ReplacePlan plan = plan_replace(search(project, tea).order("orders.py", tea, "green\ntea", 1), tea, "green\ntea");
    REQUIRE(write_plan(plan));
    CHECK(project.text("orders.py") == "tea green\ntea tea\ntea\n");
    // The tea in the new words is not one of them: it would never end.
    REQUIRE(plan.left.size() == 3);
    CHECK(plan.left[0].range == text::Range{{0, 0}, {0, 3}});
    CHECK(plan.left[1].range == text::Range{{1, 4}, {1, 7}});
    CHECK(plan.left[2].range == text::Range{{2, 0}, {2, 3}});
    CHECK(plan.left[1].line == "tea tea");
}

TEST_CASE("a file that changed after the search is left alone") {
    const test::Project project;
    project.write("orders.py", "tea\n");
    project.write("prices.py", "tea\n");
    const text::SearchFor tea{"tea"};
    const Answer answer = search(project, tea);
    project.write("orders.py", "x\ntea\n");
    CHECK(plan_replace(answer.order("orders.py", tea, "coffee"), tea, "coffee").trouble == "It changed after the search");
    CHECK(project.text("orders.py") == "x\ntea\n");
    // The word is where it was, but its line is another one: it may be done already.
    project.write("orders.py", "teapot\n");
    CHECK(plan_replace(answer.order("orders.py", tea, "teapot"), tea, "teapot").trouble == "It changed after the search");
    // Between working it out and writing it, too.
    const ReplacePlan plan = plan_replace(answer.order("prices.py", tea, "coffee"), tea, "coffee");
    REQUIRE(plan.trouble.empty());
    project.write("prices.py", "other words\n");
    CHECK_FALSE(write_plan(plan));
    CHECK(project.text("prices.py") == "other words\n");
}

TEST_CASE("what a pattern caught has to be what the list showed") {
    const test::Project project;
    project.write("orders.py", "tea = 1\n");
    const text::SearchFor wanted = pattern(R"((\w+) = 1)");
    const ReplaceOrder order = search(project, wanted).order("orders.py", wanted, "$1 = 2");
    project.write("orders.py", "pie = 1\n"); // still a match, at the same place
    CHECK(plan_replace(order, wanted, "$1 = 2").trouble == "It changed after the search");
}

TEST_CASE("a file whose encoding cannot hold the new words is left alone") {
    const test::Project project;
    const std::string bytes = "caf\xE9\n";
    project.write("old.txt", bytes);
    const text::SearchFor cafe{"café"};
    const ReplacePlan plan = plan_replace(search(project, cafe).order("old.txt", cafe, "\u8336"), cafe, "\u8336");
    CHECK(plan.trouble == "Its encoding, Windows-1252, cannot hold the new words");
    CHECK(project.text("old.txt") == bytes);
}

TEST_CASE("a file that is open and changed gets edits instead of new bytes") {
    const test::Project project;
    const std::string path = project.write("orders.py", "old\n");
    const text::Text screen("tea\n\nmore tea");
    const text::SearchFor tea{"tea"};
    ReplaceOrder order = search(project, tea, "", {{path, screen}}).order("orders.py", tea, "coffee");
    order.open = screen;
    const ReplacePlan plan = plan_replace(order, tea, "coffee");
    REQUIRE(plan.trouble.empty());
    REQUIRE(plan.edits.size() == 2);
    CHECK(plan.edits[1].first == text::Range{{2, 5}, {2, 8}});
    CHECK(plan.edits[1].second == "coffee");
    CHECK(project.text("orders.py") == "old\n");
}
