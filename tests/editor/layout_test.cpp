#include "editor/document.hpp"
#include "editor/layout.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <string>

using namespace guoi::editor;
using guoi::syntax::Fold;
using guoi::text::Position;
using guoi::text::Text;

namespace {

std::string shown(const Layout& layout) {
    std::string out;
    for (int i = 0; i < layout.rows(); ++i) {
        const Layout::Row row = layout.row(i);
        out += std::string(static_cast<std::size_t>(row.indent), '>');
        out += layout.line(row.line).bytes().substr(static_cast<std::size_t>(row.from), static_cast<std::size_t>(row.to - row.from)) + "|";
    }
    return out;
}

// Every place of the text must be found again from its row and cell.
void check_places(const Layout& layout) {
    for (int number = 0; number < layout.rows(); ++number) {
        const Layout::Row row = layout.row(number);
        CHECK(layout.row_of_line(row.line) == number - row.piece);
        const int end = row.last ? row.to : row.to - 1;
        for (int column = row.from; column <= end; ++column) {
            const Layout::Spot spot = layout.spot({row.line, column});
            CHECK(spot.row == number);
            CHECK(layout.place(spot.row, static_cast<float>(spot.cell)) == Position{row.line, column});
        }
    }
}

} // namespace

TEST_CASE("without folding and wrapping every line is one row") {
    const Layout layout(Text("one\ntwo\nthree"));
    CHECK(layout.rows() == 3);
    CHECK(shown(layout) == "one|two|three|");
    CHECK(layout.place(1, 99) == Position{1, 3});
    CHECK(layout.place(9, 0) == Position{2, 5});
    check_places(layout);
}

TEST_CASE("a folded part leaves its first line") {
    Layout layout(Text("a\nb\nc\nd\ne\nf"));
    layout.fold({1, 3});
    CHECK(shown(layout) == "a|b|e|f|");
    CHECK(layout.spot({2, 0}).row == 1); // a hidden place shows at the end of the line that hides it
    CHECK(layout.spot({2, 0}).cell == 1);
    layout.fold({4, 5});
    CHECK(shown(layout) == "a|b|e|");
    check_places(layout);
    layout.unfold(1);
    CHECK(shown(layout) == "a|b|c|d|e|");
    CHECK(layout.reveal(5));
    CHECK(layout.rows() == 6);
}

TEST_CASE("opening a folded part keeps the ones inside it folded") {
    Layout layout(Text("0\n1\n2\n3\n4\n5\n6"));
    layout.fold({2, 3});
    layout.fold({1, 5});
    CHECK(shown(layout) == "0|1|6|");
    layout.unfold(1);
    CHECK(shown(layout) == "0|1|2|4|5|6|");
}

TEST_CASE("long lines break after a word and keep their indent") {
    Layout layout(Text("  one two three four\nshort\nabcdefghijklmnop"));
    layout.set_shape(4, 10);
    CHECK(shown(layout) == "  one two |>>three |>>four|short|abcdefghij|klmnop|");
    check_places(layout);
    layout.fold({0, 1});
    CHECK(shown(layout) == "  one two |>>three |>>four|abcdefghij|klmnop|");
    layout.set_shape(4, 0);
    CHECK(shown(layout) == "  one two three four|abcdefghijklmnop|");
}

TEST_CASE("every piece of a long line fits into the window, and breaks as late as it can, after a word") {
    std::mt19937 random(5);
    const std::vector<std::string> signs = {"a", "b", "c", "longerword", " ", " ", "  ", "\t", "é", "日", "e\u0301", "👍"};
    for (int round = 0; round < 400; ++round) {
        std::string bytes(random() % 12, ' ');
        for (int i = 0; i < 60; ++i) bytes += signs[random() % signs.size()];
        const Line line(bytes, 4);
        const int width = 6 + static_cast<int>(random() % 30);
        const Pieces pieces = pieces_of(line, width);
        const auto space = [&](int column) { return bytes[static_cast<std::size_t>(column)] == ' ' || bytes[static_cast<std::size_t>(column)] == '\t'; };
        int from = 0;
        for (std::size_t i = 0; i <= pieces.starts.size(); ++i) {
            const bool last = i == pieces.starts.size();
            const int room = i == 0 ? width : width - pieces.indent;
            const int to = last ? line.size() : pieces.starts[i];
            int end = to;
            while (end > from && space(end - 1)) --end;
            CAPTURE(bytes);
            CHECK(from < to);
            CHECK(line.cell_of(end) - line.cell_of(from) <= room);
            if (last) break;
            int next = to; // the end of the next word: with it this piece would be too wide
            while (next < line.size() && !space(next)) ++next;
            if (space(to - 1)) CHECK(line.cell_of(next) - line.cell_of(from) > room);
            else CHECK(bytes.find_first_of(" \t", static_cast<std::size_t>(std::max(from, line.indent()))) >= static_cast<std::size_t>(to));
            from = to;
        }
    }
}

TEST_CASE("a folded part follows the text, and opens when its start goes away") {
    const Text start("a\nb\nc\nd\ne\nf");
    Document document(start);
    Layout layout(start);
    document.listen([&](const Text& now, const auto& changes) { layout.changed(now, changes); });
    layout.fold({2, 4});
    document.apply({{0, 0, "x\ny\n"}});
    CHECK(shown(layout) == "x|y|a|b|c|f|");
    document.apply({{document.text().line_start(5), 0, "in\n"}}); // inside, by another view
    CHECK(shown(layout) == "x|y|a|b|c|f|");
    document.apply({{document.text().line_end(4), 0, " typed"}}); // in the line that stays
    CHECK(shown(layout) == "x|y|a|b|c typed|f|");
    document.apply({{document.text().line_end(4), 1, ""}}); // the first hidden line joins it
    CHECK(layout.folding().empty());
}

TEST_CASE("rows stay right through many random edits, wrapped and folded") {
    std::mt19937 random(11);
    std::string plain;
    for (int i = 0; i < 1500; ++i) plain += (i % 5 == 0) ? "a much longer line with words\n" : "short\n";
    Document document{Text(plain)};
    Layout layout(document.text());
    layout.set_shape(4, 12);
    document.listen([&](const Text& now, const auto& changes) { layout.changed(now, changes); });
    for (int i = 0; i < 400; ++i) {
        const std::size_t size = document.text().size();
        std::vector<guoi::text::Edit> edits;
        for (int n = 0; n < 1 + i % 3; ++n) edits.push_back({random() % (size + 1), random() % 30, i % 2 ? "new words here\nand\n" : "z"});
        document.apply(edits);
        if (i % 7 == 0) layout.fold({static_cast<int>(random() % 900), static_cast<int>(random() % 900)});
        if (i % 11 == 0) layout.unfold_all();
        if (i % 90 == 0) document.undo();
    }
    Layout fresh(document.text());
    fresh.set_shape(4, 12);
    fresh.fold_all(layout.folding().outer());
    CHECK(shown(layout) == shown(fresh));
    check_places(layout);
}

TEST_CASE("cells of a very long line are found without walking it from the start") {
    std::string bytes;
    for (int i = 0; i < 4000; ++i) bytes += i % 9 == 0 ? "\t" : (i % 7 == 0 ? "é" : "ab ");
    const Line line(bytes, 4);
    int cell = 0;
    for (int column = 0; column < line.size();) {
        CHECK(line.cell_of(column) == cell);
        CHECK(line.column_at(static_cast<float>(cell) + 0.1f, false) == column);
        const bool tab = bytes[static_cast<std::size_t>(column)] == '\t';
        cell += tab ? 4 - cell % 4 : 1;
        column += bytes.compare(static_cast<std::size_t>(column), 2, "é") == 0 ? 2 : 1;
    }
    CHECK(line.cells() == cell);
}
