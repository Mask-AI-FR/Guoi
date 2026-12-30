#include "terminal/box_signs.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace guoi::terminal {

namespace {

using bamboo::Rect;
using Rects = std::vector<bamboo::RectPaint>;

// The lines of U+2500 to U+257F from the middle of the cell to the left, up,
// right and down: 1 thin, 2 thick, 3 double. Made from their Unicode names.
constexpr std::array<const char*, 128> kArms = {
    "1010", "2020", "0101", "0202", "1010", "2020", "0101", "0202", "1010", "2020", "0101", "0202", "0011", "0021", "0012", "0022",
    "1001", "2001", "1002", "2002", "0110", "0120", "0210", "0220", "1100", "2100", "1200", "2200", "0111", "0121", "0211", "0112",
    "0212", "0221", "0122", "0222", "1101", "2101", "1201", "1102", "1202", "2201", "2102", "2202", "1011", "2011", "1021", "2021",
    "1012", "2012", "1022", "2022", "1110", "2110", "1120", "2120", "1210", "2210", "1220", "2220", "1111", "2111", "1121", "2121",
    "1211", "1112", "1212", "2211", "1221", "2112", "1122", "2221", "2122", "2212", "1222", "2222", "1010", "2020", "0101", "0202",
    "3030", "0303", "0031", "0013", "0033", "3001", "1003", "3003", "0130", "0310", "0330", "3100", "1300", "3300", "0131", "0313",
    "0333", "3101", "1303", "3303", "3031", "1013", "3033", "3130", "1310", "3330", "3131", "1313", "3333", "0011", "1001", "1100",
    "0110", "0000", "0000", "0000", "1000", "0100", "0010", "0001", "2000", "0200", "0020", "0002", "1020", "0102", "2010", "0201"};

enum Side { left, up, right, down };
constexpr int kDouble = 3;

// Lines and parts of one cell, in dots of the screen from its top left corner.
class Drawing {
public:
    Drawing(const Pen& pen, Rects& out)
        : width(std::round(pen.cell.w / pen.pixel)), height(std::round(pen.cell.h / pen.pixel)), thin(std::max(std::round(pen.thin / pen.pixel), 1.0f)), m_pen(pen), m_out(out) {}

    const float width;
    const float height;
    const float thin;

    void fill(const Rect& part, float strength = 1) {
        if (part.w <= 0 || part.h <= 0 || strength <= 0.02f) return;
        const float dot = m_pen.pixel;
        const Rect place{m_pen.cell.x + part.x * dot, m_pen.cell.y + part.y * dot, part.w * dot, part.h * dot};
        m_out.push_back({place, bamboo::with_alpha(m_pen.colour, strength * static_cast<float>(m_pen.colour.a) / 255)});
    }
    // Where a line of this width begins, so that it lies in the middle.
    [[nodiscard]] static float middle(float size, float line) { return std::floor((size - line) / 2); }

private:
    const Pen& m_pen;
    Rects& m_out;
};

// Where a line lies across, from where a thin one in the middle begins.
struct Extent {
    float from = 0;
    float to = 0;
};

Extent extent_of(int arm, float thin) {
    if (arm == 2) return {-std::floor(thin / 2), 2 * thin - std::floor(thin / 2)};
    if (arm == kDouble) return {-thin, 2 * thin};
    return {0, thin};
}

// Where the lines from both sides end in the middle: `to` for the one from the
// left or from above, `from` for the other. They close a corner, stop at a
// double line that goes on, or meet.
Extent end_of_single(int before, int behind, bool meets_another, float thin) {
    if (before != kDouble && behind != kDouble) return extent_of(std::max(before, behind), thin);
    if (meets_another) return {0, thin};
    return before == kDouble && behind == kDouble ? Extent{thin, 0} : Extent{-thin, 2 * thin};
}

// The same for one of the two lines of a double one; `near` crosses on its side.
Extent end_of_double(int near, int far, float thin) {
    if (near == kDouble) return {thin, 0}; // the inner corner
    return extent_of(near != 0 ? near : far, thin);
}

// One line from the edge of the cell to the middle.
void draw_arm(Drawing& to, Side side, Extent across, Extent end) {
    const float x = Drawing::middle(to.width, to.thin);
    const float y = Drawing::middle(to.height, to.thin);
    const float line = across.to - across.from;
    if (side == left) to.fill({0, y + across.from, x + end.to, line});
    if (side == right) to.fill({x + end.from, y + across.from, to.width - x - end.from, line});
    if (side == up) to.fill({x + across.from, 0, line, y + end.to});
    if (side == down) to.fill({x + across.from, y + end.from, line, to.height - y - end.from});
}

void draw_arms(Drawing& to, const std::array<int, 4>& arms) {
    const float thin = to.thin;
    for (int side = 0; side < 4; ++side) {
        const int arm = arms[static_cast<std::size_t>(side)];
        if (arm == 0) continue;
        const bool lies = side == left || side == right;
        const int before = arms[lies ? up : left]; // what crosses it above, or on its left
        const int behind = arms[lies ? down : right];
        if (arm != kDouble) {
            const int opposite = arms[static_cast<std::size_t>((side + 2) % 4)];
            draw_arm(to, static_cast<Side>(side), extent_of(arm, thin), end_of_single(before, behind, opposite != 0 && opposite != kDouble, thin));
        } else {
            draw_arm(to, static_cast<Side>(side), {-thin, 0}, end_of_double(before, behind, thin));
            draw_arm(to, static_cast<Side>(side), {thin, 2 * thin}, end_of_double(behind, before, thin));
        }
    }
}

void draw_dashes(Drawing& to, bool lying, int count, Extent across) {
    const float size = (lying ? to.width : to.height) / static_cast<float>(count);
    const float gap = std::max(std::round(size * 0.35f), 1.0f);
    const float place = Drawing::middle(lying ? to.height : to.width, to.thin) + across.from;
    const float line = across.to - across.from;
    for (int i = 0; i < count; ++i) {
        const float from = std::round(static_cast<float>(i) * size + gap / 2);
        const float length = std::round(static_cast<float>(i + 1) * size - gap / 2) - from;
        if (lying) to.fill({from, place, length, line});
        else to.fill({place, from, line, length});
    }
}

// A round corner from the middle of one side to the middle of another.
void draw_round_corner(Drawing& to, bool goes_right, bool goes_down) {
    const float line = to.thin;
    const float x = Drawing::middle(to.width, line) + line / 2;
    const float y = Drawing::middle(to.height, line) + line / 2;
    const float radius = x; // so the middle of the circle lies between dots
    const float centre_x = goes_right ? x + radius : x - radius;
    const float centre_y = goes_down ? y + radius : y - radius;
    if (goes_right) to.fill({centre_x, y - line / 2, to.width - centre_x, line});
    else to.fill({0, y - line / 2, centre_x, line});
    if (goes_down) to.fill({x - line / 2, centre_y, line, to.height - centre_y});
    else to.fill({x - line / 2, 0, line, centre_y});
    // A quarter of a circle, dot by dot; dots on its edge are weaker.
    const float reach = radius + line;
    for (float dot_y = 0; dot_y < reach; ++dot_y) {
        for (float dot_x = 0; dot_x < reach; ++dot_x) {
            const float away = std::hypot(dot_x + 0.5f, dot_y + 0.5f) - radius;
            const float strength = std::clamp(line / 2 + 0.5f - std::abs(away), 0.0f, 1.0f);
            to.fill({goes_right ? centre_x - dot_x - 1 : centre_x + dot_x, goes_down ? centre_y - dot_y - 1 : centre_y + dot_y, 1, 1}, strength);
        }
    }
}

bool draw_line_sign(int number, Drawing& to) {
    if (number >= 0x6D && number <= 0x70) {
        draw_round_corner(to, number == 0x6D || number == 0x70, number <= 0x6E);
        return true;
    }
    if (number >= 0x71 && number <= 0x73) return false; // slanted ones
    const char* words = kArms[static_cast<std::size_t>(number)];
    std::array<int, 4> arms{};
    for (std::size_t i = 0; i < 4; ++i) arms[i] = words[i] - '0';
    const int dashes = number >= 0x4C && number <= 0x4F ? 2 : number >= 0x04 && number <= 0x07 ? 3 : number >= 0x08 && number <= 0x0B ? 4 : 0;
    if (dashes > 0) draw_dashes(to, arms[left] != 0, dashes, extent_of(std::max(arms[left], arms[up]), to.thin));
    else draw_arms(to, arms);
    return true;
}

float eighths(float size, int count) { return std::round(size * static_cast<float>(count) / 8); }

// `which`: 1 top left, 2 top right, 4 bottom left, 8 bottom right.
void draw_quarters(int which, Drawing& to) {
    const float x = eighths(to.width, 4);
    const float y = eighths(to.height, 4);
    if (which & 1) to.fill({0, 0, x, y});
    if (which & 2) to.fill({x, 0, to.width - x, y});
    if (which & 4) to.fill({0, y, x, to.height - y});
    if (which & 8) to.fill({x, y, to.width - x, to.height - y});
}

// U+2580 to U+259F: halves, eighths, quarters and shades.
void draw_block(int number, Drawing& to) {
    if (number == 0x00) return to.fill({0, 0, to.width, eighths(to.height, 4)});
    if (number <= 0x08) return to.fill({0, to.height - eighths(to.height, number), to.width, eighths(to.height, number)});
    if (number <= 0x0F) return to.fill({0, 0, eighths(to.width, 16 - number), to.height});
    if (number == 0x10) return to.fill({eighths(to.width, 4), 0, to.width - eighths(to.width, 4), to.height});
    if (number <= 0x13) return to.fill({0, 0, to.width, to.height}, 0.25f * static_cast<float>(number - 0x10));
    if (number == 0x14) return to.fill({0, 0, to.width, std::max(eighths(to.height, 1), 1.0f)});
    if (number == 0x15) return to.fill({to.width - std::max(eighths(to.width, 1), 1.0f), 0, std::max(eighths(to.width, 1), 1.0f), to.height});
    constexpr std::array<int, 10> kQuarters = {4, 8, 1, 13, 9, 7, 11, 2, 6, 14};
    draw_quarters(kQuarters[static_cast<std::size_t>(number - 0x16)], to);
}

// U+2800 to U+28FF: eight small dots, used for graphs.
void draw_dots(int number, Drawing& to) {
    constexpr std::array<std::array<int, 2>, 8> kPlaces = {{{0, 0}, {0, 1}, {0, 2}, {1, 0}, {1, 1}, {1, 2}, {0, 3}, {1, 3}}};
    const float size = std::max(std::round(to.width / 4), 1.0f);
    for (std::size_t i = 0; i < kPlaces.size(); ++i) {
        if (!(number & (1 << i))) continue;
        const float x = to.width * (static_cast<float>(kPlaces[i][0]) * 2 + 1) / 4 - size / 2;
        const float y = to.height * (static_cast<float>(kPlaces[i][1]) * 2 + 1) / 8 - size / 2;
        to.fill({std::round(x), std::round(y), size, size});
    }
}

// The ends of coloured plates in a prompt: triangles (U+E0B0, U+E0B2) and half
// circles (U+E0B4, U+E0B6), pointing to the right or to the left.
void draw_plate_end(bool round, bool to_the_right, Drawing& to) {
    for (float row = 0; row < to.height; ++row) {
        const float away = std::abs((row + 0.5f) / to.height * 2 - 1); // from the middle, 0 to 1
        const float size = to.width * (round ? std::sqrt(1 - away * away) : 1 - away);
        const float whole = std::floor(size);
        to.fill({to_the_right ? 0 : to.width - whole, row, whole, 1});
        to.fill({to_the_right ? whole : to.width - whole - 1, row, 1, 1}, size - whole);
    }
}

bool is_plate_end(char32_t sign) { return sign == 0xE0B0 || sign == 0xE0B2 || sign == 0xE0B4 || sign == 0xE0B6; }

} // namespace

bool draw_box_sign(char32_t sign, const Pen& pen, Rects& out) {
    Drawing to(pen, out);
    if (sign >= 0x2500 && sign <= 0x257F) return draw_line_sign(static_cast<int>(sign - 0x2500), to);
    if (sign >= 0x2580 && sign <= 0x259F) return draw_block(static_cast<int>(sign - 0x2580), to), true;
    if (sign >= 0x2800 && sign <= 0x28FF) return draw_dots(static_cast<int>(sign - 0x2800), to), true;
    if (is_plate_end(sign)) return draw_plate_end(sign >= 0xE0B4, sign == 0xE0B0 || sign == 0xE0B4, to), true;
    return false;
}

} // namespace guoi::terminal
