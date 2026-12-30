#include "window/palette_rows.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using namespace guoi::window;
using Marks = std::vector<std::pair<std::size_t, std::size_t>>;

namespace {

std::vector<std::string> words_of(const std::vector<PaletteRow>& rows) {
    std::vector<std::string> out;
    for (const PaletteRow& row : rows) out.push_back(row.words);
    return out;
}
using Words = std::vector<std::string>;

} // namespace

TEST_CASE("the first sign says what is looked for") {
    CHECK(read_typed("orders").looking == Looking::anything);
    CHECK(read_typed(" > save ").looking == Looking::commands);
    CHECK(read_typed(" > save ").words == "save");
    CHECK(read_typed("@total").looking == Looking::functions);
    CHECK(read_typed(":12").looking == Looking::line);
    CHECK(read_typed("  ").words.empty());
}

TEST_CASE("commands are found by their words, with their shortcut") {
    int ran = 0;
    const std::vector<keys::Command> commands = {
        {.id = "file.save", .title = "Save", .chords = keys::chords({"Ctrl+S"}), .run = [&ran] { ++ran; }},
        {.id = "file.save_all", .title = "Save all files", .chords = keys::chords({"Ctrl+Shift+S"})},
        {.id = "view.wrap", .title = "Wrap long lines"},
        {.id = "never", .title = "Save nothing", .enabled = [] { return false; }}};
    CHECK(words_of(command_rows("", commands, 10)) == Words{"Save", "Save all files", "Wrap long lines"});
    const auto rows = command_rows("save", commands, 10);
    REQUIRE(words_of(rows) == Words{"Save", "Save all files"});
    CHECK(rows[0].note == "Ctrl S");
    CHECK(rows[1].marks == Marks{{0, 4}});
    rows[0].run();
    CHECK(ran == 1);
    CHECK(words_of(command_rows("lines", commands, 10)) == Words{"Wrap long lines"});
    CHECK(command_rows("save", commands, 1).size() == 1);
}

TEST_CASE("functions keep their order until something is typed") {
    std::vector<syntax::Symbol> symbols(3);
    symbols[0].name = "Item";
    symbols[1].name = "cost";
    symbols[1].depth = 1;
    symbols[1].name_range = {{9, 4}, {9, 8}};
    symbols[1].first_line = 9;
    symbols[2].name = "total_cost";
    text::Range went;
    const auto go = [&went](text::Range range) { went = range; };
    const auto all = function_rows("", symbols, go);
    CHECK(words_of(all) == Words{"Item", "cost", "total_cost"});
    CHECK(all[1].depth == 1);
    CHECK(all[1].note == "10");
    const auto some = function_rows("cost", symbols, go);
    REQUIRE(words_of(some) == Words{"cost", "total_cost"});
    some[0].run();
    CHECK(went == text::Range{{9, 4}, {9, 8}});
}

TEST_CASE("a found file shows its name first and marks the typed letters in it") {
    std::string opened;
    const PaletteRow row = found_row({"/p/shop/orders.py", "shop/orders.py", {0, 5, 6, 7}, 1}, [&](const std::string& path) { opened = path; });
    CHECK(row.words == "orders.py");
    CHECK(row.place == "shop");
    CHECK(row.marks == Marks{{0, 3}});
    row.run();
    CHECK(opened == "/p/shop/orders.py");
}

TEST_CASE("a line stays inside the text") {
    text::Range went;
    const auto go = [&went](text::Range range) { went = range; };
    CHECK(line_rows("", 20, go).empty());
    CHECK(line_rows("x", 20, go).empty());
    CHECK(words_of(line_rows("12:4", 20, go)) == Words{"Go to line 12, column 4"});
    const auto far = line_rows("500", 20, go);
    REQUIRE(words_of(far) == Words{"Go to line 20"});
    far[0].run();
    CHECK(went.start == text::Position{19, 0});
}

TEST_CASE("several places show the code that stands there") {
    const std::vector<NamedPlace> places = {{{"/p/shop/orders.py", {{11, 4}, {11, 8}}}, "    total(order)"}, {{"/p/a.py", {{0, 0}, {0, 0}}}, ""}};
    const auto rows = place_rows(places, "/p", [](const lsp::Place&) {});
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].words == "total(order)");
    CHECK(rows[0].note == "orders.py:12");
    CHECK(rows[1].words == "a.py");
    CHECK(rows[1].note == "line 1");
    CHECK(words_of(fitting_rows("order", rows)) == Words{"total(order)"});
    CHECK(words_of(fitting_rows("a.py", rows)) == Words{"a.py"});
    CHECK(fitting_rows("", rows).size() == 2);
}

TEST_CASE("beside files only commands with a word that begins like the typed one") {
    std::vector<keys::Command> commands(3);
    commands[0].title = "Show or hide the terminal";
    commands[1].title = "New terminal";
    commands[2].title = "Open an earlier folder";
    CHECK(words_of(commands_beside_files("ter", commands)) == Words{"Show or hide the terminal", "New terminal"});
    CHECK(words_of(commands_beside_files("NEW te", commands)) == Words{"New terminal"});
    CHECK(commands_beside_files("new te", commands).front().marks == std::vector<std::pair<std::size_t, std::size_t>>{{0, 3}, {4, 6}});
    CHECK(commands_beside_files("ord", commands).empty());
    CHECK(commands_beside_files("erminal", commands).empty());
}
