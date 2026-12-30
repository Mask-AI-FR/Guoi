// One row of a terminal, kept small: every terminal remembers ten thousand.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace guoi::terminal {

// A colour the way the program asked for it. It becomes a real one when it is
// drawn, so old rows follow a change of the theme too.
struct Colour {
    enum class Kind : std::uint8_t { usual, numbered, exact };
    Kind kind = Kind::usual;
    std::uint8_t red = 0; // the number, 0 to 255, for a numbered one
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    friend bool operator==(const Colour&, const Colour&) = default;
};

struct Style {
    Colour letters;
    Colour behind;
    bool bold = false;
    bool italic = false;
    bool underlined = false;
    bool crossed_out = false;
    bool swapped = false; // letters and background change places
    bool hidden = false;
    bool weak = false;
    friend bool operator==(const Style&, const Style&) = default;
};

// In the cell behind a sign that is two cells wide.
inline constexpr char32_t kSecondHalf = 0x110000; // no sign has this number

struct Line {
    struct Span {
        int end = 0; // the first cell behind it
        Style style;
    };
    std::u32string cells;    // one sign per cell; 0 where nothing was written
    std::vector<Span> spans; // cells behind the last one look as usual
    std::vector<std::pair<int, std::u32string>> marks; // accents on top of the sign in a cell
    bool continues = false;  // it goes on from the row above, without a line break
};

void add_cell(Line& line, char32_t sign, const Style& style);
// Takes away what nobody can see at the end.
void trim(Line& line);

// The words in the cells from `from` up to `to`, without spaces at the end.
[[nodiscard]] std::string text_of(const Line& line, int from = 0, int to = 1 << 30);
// The same with them: a row that goes on in the next one may end with a space.
[[nodiscard]] std::string whole_text_of(const Line& line, int from = 0, int to = 1 << 30);
void append_sign(std::string& text, char32_t sign);

// One long row out of rows that belong together and were `width` cells wide.
[[nodiscard]] Line joined(std::span<const Line> rows, int width);
// The other way round.
[[nodiscard]] std::vector<Line> broken(const Line& line, int columns);

} // namespace guoi::terminal
