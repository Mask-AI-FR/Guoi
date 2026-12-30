// What a closed file leaves behind. Asked from the allocator: what the desktop
// says about the memory of a program also counts what is free inside of it.
#include "whole_window.hpp"

#include <doctest/doctest.h>
#include <malloc.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace guoi;

namespace {

double megabytes_in_use() {
    const struct mallinfo2 now = ::mallinfo2(); // zeros when a checker brings its own allocator
    return static_cast<double>(now.uordblks + now.hblkhd) / (1 << 20);
}

std::string long_line(std::size_t size) {
    std::string out = "const breads = [";
    while (out.size() < size) out += "{\"price\": 3, \"name\": \"bread\"}, ";
    return out + "];";
}

} // namespace

TEST_CASE("a closed file leaves no memory behind") {
    test::WholeWindow window({{"breads.js", long_line(1'000'000)}, {"cake.js", "const cake = 1;\n"}});
    if (!window.works()) return;
    // The first file brings what stays for all: the parser and its colours.
    window.click_in_side_bar("cake.js");
    window.press('1', keys::kCtrl);
    const double before = megabytes_in_use();
    window.click_in_side_bar("breads.js");
    window.press('1', keys::kCtrl);
    window.type("q");
    window.press('Z', keys::kCtrl);
    window.press('W', keys::kCtrl);
    window.stage().wait(3);
    window.settle();
    const std::vector<std::string> tabs = window.window().tab_names();
    REQUIRE(std::ranges::count(tabs, "breads.js") == 0);
    CHECK(megabytes_in_use() - before < 10);
}
