#include "terminal/box_signs.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <string>

using namespace guoi::terminal;

namespace {

// How much of the dot in this column and row is filled.
float strength_at(const std::vector<bamboo::RectPaint>& rects, int column, int row) {
    float out = 0;
    for (const auto& [rect, colour] : rects) {
        if (rect.contains(static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f)) out += static_cast<float>(colour.a) / 255;
    }
    return out;
}

// Draws a sign with letters: "#" for a dot that is filled, "+" for a weak one.
std::string picture(char32_t sign, int width, int height) {
    std::vector<bamboo::RectPaint> rects;
    if (!draw_box_sign(sign, {{0, 0, static_cast<float>(width), static_cast<float>(height)}, 1, 1, {255, 255, 255}}, rects)) return "font";
    std::string out;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float strength = strength_at(rects, x, y);
            out += strength > 0.7f ? '#' : (strength > 0.1f ? '+' : '.');
        }
        out += '\n';
    }
    return out;
}

} // namespace

TEST_CASE("lines go from edge to edge and close their corners") {
    CHECK(picture(U'─', 5, 3) == ".....\n#####\n.....\n");
    CHECK(picture(U'│', 5, 3) == "..#..\n..#..\n..#..\n");
    CHECK(picture(U'┌', 5, 5) == ".....\n.....\n..###\n..#..\n..#..\n");
    CHECK(picture(U'┼', 5, 5) == "..#..\n..#..\n#####\n..#..\n..#..\n");
    CHECK(picture(U'┗', 6, 5) == "..##..\n..##..\n..####\n..####\n......\n");
    CHECK(picture(U'┥', 6, 4) == "..#...\n###...\n###...\n..#...\n");
}

TEST_CASE("double lines have an inner and an outer corner, and single ones stop at them") {
    CHECK(picture(U'╔', 7, 7) == ".......\n.......\n..#####\n..#....\n..#.###\n..#.#..\n..#.#..\n");
    CHECK(picture(U'╝', 7, 7) == "..#.#..\n..#.#..\n###.#..\n....#..\n#####..\n.......\n.......\n");
    CHECK(picture(U'╬', 7, 7) == "..#.#..\n..#.#..\n###.###\n.......\n###.###\n..#.#..\n..#.#..\n");
    CHECK(picture(U'╟', 7, 5) == "..#.#..\n..#.#..\n..#.###\n..#.#..\n..#.#..\n");
    CHECK(picture(U'╫', 7, 5) == "..#.#..\n..#.#..\n#######\n..#.#..\n..#.#..\n");
    CHECK(picture(U'╒', 7, 7) == ".......\n.......\n...####\n...#...\n...####\n...#...\n...#...\n");
    CHECK(picture(U'╤', 7, 7) == ".......\n.......\n#######\n.......\n#######\n...#...\n...#...\n");
}

TEST_CASE("every line sign touches the edges that its neighbours touch") {
    // Two cells side by side or one above the other: no gap at the border.
    for (char32_t sign = 0x2500; sign < 0x2580; ++sign) {
        const std::string all = picture(sign, 8, 16);
        if (all == "font") {
            CHECK(sign >= 0x2571);
            CHECK(sign <= 0x2573);
            continue;
        }
        CHECK_MESSAGE(all.find('#') != std::string::npos, static_cast<unsigned>(sign));
    }
    for (const char32_t sign : U"├┤┬┴┼╭╮╯╰╱") {
        if (sign == 0 || sign == U'╱') continue;
        const std::string all = picture(sign, 8, 16);
        const bool to_the_left = std::u32string_view(U"┤┬┴┼╮╯").find(sign) != std::u32string_view::npos;
        CHECK((all[7 * 9] == '#') == to_the_left);
        const bool down = std::u32string_view(U"├┤┬┼╭╮").find(sign) != std::u32string_view::npos;
        CHECK((all[15 * 9 + 3] == '#') == down);
    }
}

TEST_CASE("blocks fill their part exactly") {
    CHECK(picture(U'█', 3, 2) == "###\n###\n");
    CHECK(picture(U'▄', 2, 4) == "..\n..\n##\n##\n");
    CHECK(picture(U'▀', 2, 4) == "##\n##\n..\n..\n");
    CHECK(picture(U'▌', 4, 1) == "##..\n");
    CHECK(picture(U'▐', 4, 1) == "..##\n");
    CHECK(picture(U'▁', 1, 8) == ".\n.\n.\n.\n.\n.\n.\n#\n");
    CHECK(picture(U'▟', 2, 2) == ".#\n##\n");
    CHECK(picture(U'▚', 2, 2) == "#.\n.#\n");
    CHECK(picture(U'▒', 2, 1) == "++\n");
}

TEST_CASE("dots and the ends of plates") {
    CHECK(picture(0x28FF, 4, 8) == "....\n.#.#\n....\n.#.#\n....\n.#.#\n....\n.#.#\n");
    CHECK(picture(0x2841, 4, 8) == "....\n.#..\n....\n....\n....\n....\n....\n.#..\n");
    CHECK(picture(0xE0B0, 4, 5) == "#...\n##+.\n####\n##+.\n#...\n"); // what is behind it goes on in it
    CHECK(picture(0xE0B2, 4, 5) == "...#\n.+##\n####\n.+##\n...#\n");
    CHECK(picture(U'a', 4, 4) == "font");
}
