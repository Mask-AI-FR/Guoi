// What a program has written, as rows of signs. Understands the codes for
// colours, places and so on (libvterm does), and turns keys and the mouse into
// the codes programs expect. No threads, no pixels.
#pragma once

#include "terminal/history.hpp"
#include "terminal/line.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace guoi::terminal {

inline constexpr int kMostRows = 10000; // kept above the screen

struct Size {
    int columns = 80;
    int rows = 24;
    friend bool operator==(const Size&, const Size&) = default;
};

struct Caret {
    enum class Shape { usual, block, bar, under }; // usual: the program did not ask for one
    std::int64_t row = 0;                          // counted like all rows, see Screen
    int cell = 0;
    Shape shape = Shape::usual;
    bool shown = true;
    friend bool operator==(const Caret&, const Caret&) = default;
};

// Words from the clipboard, as the keys would send them: \r for each line
// break. Signs that are orders, such as the one of Ctrl+C, are left out.
[[nodiscard]] std::string as_typed(std::string_view text);

// Rows are counted from the start of the program: first those that left the
// screen, then the ones on it. A number stays with its words, until the width
// of the screen changes.
class Screen {
public:
    explicit Screen(Size size, int most_rows = kMostRows);
    ~Screen();
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    void feed(std::string_view bytes);
    // Answers to the program and what the functions below produced, for the
    // program to read.
    [[nodiscard]] std::string take_answers();

    [[nodiscard]] Size size() const { return m_size; }
    // `follow` is a row somebody looks at. Returns its new number.
    std::int64_t resize(Size size, std::int64_t follow = 0);
    // The same while the program in front edits its line itself, as a shell does
    // at its prompt. It draws that line again and goes up by the rows it had
    // before, so these are neither joined nor broken: otherwise it would clear
    // the row above them, or leave a piece of the old prompt there.
    std::int64_t resize_at_prompt(Size size, std::int64_t follow = 0);
    // Empties everything but the row with the caret.
    void clear();

    [[nodiscard]] std::int64_t first_row() const { return m_history.first(); }
    [[nodiscard]] std::int64_t screen_row() const { return m_history.end(); } // the top one on the screen
    [[nodiscard]] std::int64_t end_row() const { return m_history.end() + m_size.rows; }
    [[nodiscard]] Line row(std::int64_t number) const;
    [[nodiscard]] Caret caret() const;

    [[nodiscard]] bool full_screen() const { return m_full_screen; } // vim, less: they fill it themselves
    [[nodiscard]] bool wants_mouse() const { return m_wants_mouse; }
    [[nodiscard]] std::uint64_t changes() const { return m_changes; } // grows with every change
    [[nodiscard]] bool take_bell();

    // `key` and `mods` as in keys.hpp. False when the key writes a sign, which
    // comes by itself.
    bool key(int key, int mods);
    void sign(char32_t sign, int mods);
    void paste(std::string_view text);
    void focus(bool on);
    // On the screen, from 0. `button`: 1 left, 2 middle, 3 right, 4 and 5 the wheel.
    void mouse_moved(int row, int cell, int mods);
    void mouse_pressed(int button, bool down, int mods);

    // Asked when a program wants to know a colour: 0 to 255, or one of these.
    static constexpr int kLetters = 256;
    static constexpr int kBehind = 257;
    static constexpr int kCaret = 258;
    // An exact colour. Without this function nobody gets an answer.
    std::function<Colour(int number)> colour;

private:
    struct Engine; // libvterm and what it calls
    void answer_colours(int question, std::string_view words);
    [[nodiscard]] int rows_above() const; // that belong to the first line on the screen
    [[nodiscard]] int free_rows() const;  // behind the last word and the caret
    void set_rows(int rows);              // at the width of now

    std::unique_ptr<Engine> m_engine;
    History m_history;
    Size m_size;
    std::string m_answers;
    std::uint64_t m_changes = 0;
    Caret::Shape m_caret_shape = Caret::Shape::usual;
    bool m_caret_shown = true;
    bool m_full_screen = false;
    bool m_wants_mouse = false;
    bool m_bell = false;
};

} // namespace guoi::terminal
