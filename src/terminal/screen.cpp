#include "terminal/screen.hpp"

#include "keys/keys.hpp"
#include "terminal/cells.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <span>
#include <utility>

namespace guoi::terminal {

namespace {

constexpr std::size_t kLongestQuestion = 200; // a question for colours is short

VTermModifier engine_mods(int mods) {
    int out = VTERM_MOD_NONE;
    if (mods & keys::kShift) out |= VTERM_MOD_SHIFT;
    if (mods & keys::kAlt) out |= VTERM_MOD_ALT;
    if (mods & keys::kCtrl) out |= VTERM_MOD_CTRL;
    return static_cast<VTermModifier>(out);
}

// Keys whose codes libvterm knows; they depend on what the program asked for.
VTermKey engine_key(int key) {
    switch (key) {
        case keys::kUp: return VTERM_KEY_UP;
        case keys::kDown: return VTERM_KEY_DOWN;
        case keys::kLeft: return VTERM_KEY_LEFT;
        case keys::kRight: return VTERM_KEY_RIGHT;
        case keys::kInsert: return VTERM_KEY_INS;
        case keys::kDelete: return VTERM_KEY_DEL;
        case keys::kHome: return VTERM_KEY_HOME;
        case keys::kEnd: return VTERM_KEY_END;
        case keys::kPageUp: return VTERM_KEY_PAGEUP;
        case keys::kPageDown: return VTERM_KEY_PAGEDOWN;
        default: break;
    }
    if (key >= keys::kF1 && key <= keys::kF12) return static_cast<VTermKey>(VTERM_KEY_FUNCTION(key - keys::kF1 + 1));
    return VTERM_KEY_NONE;
}

// The code of Ctrl with a sign, as terminals have sent it since the first ones.
// Nothing for signs that have none.
std::optional<char> control_code(char32_t sign) {
    if (sign >= U'a' && sign <= U'z') return static_cast<char>(sign - U'a' + 1);
    if (sign >= U'@' && sign <= U'_') return static_cast<char>(sign - U'@');
    if (sign == U' ') return '\0';
    if (sign == U'/' || sign == U'-') return '\x1F';
    if (sign == U'?') return '\x7F';
    // Not the digits, which have codes too: on a French keyboard other signs
    // are printed on those keys, and only the key's number arrives here.
    return std::nullopt;
}

} // namespace

struct Screen::Engine {
    VTerm* term = nullptr;
    VTermScreen* screen = nullptr;
    VTermState* state = nullptr;
    std::string question; // pieces of a question for colours
    bool blinks = true;
    int widest_back = 0;    // rows with more cells do not come back to the screen
    bool whole_back = true; // nor do parts of a longer line, while the width changes

    ~Engine() {
        if (term) vterm_free(term);
    }

    // What libvterm calls. `to` is the Screen.
    static Screen& of(void* to) { return *static_cast<Screen*>(to); }

    static void output(const char* bytes, std::size_t size, void* to) { of(to).m_answers.append(bytes, size); }

    static int bell(void* to) {
        of(to).m_bell = true;
        return 1;
    }

    static int property(VTermProp prop, VTermValue* value, void* to) {
        Screen& own = of(to);
        if (prop == VTERM_PROP_CURSORVISIBLE) own.m_caret_shown = value->boolean;
        if (prop == VTERM_PROP_ALTSCREEN) own.m_full_screen = value->boolean;
        if (prop == VTERM_PROP_MOUSE) own.m_wants_mouse = value->number != VTERM_PROP_MOUSE_NONE;
        if (prop == VTERM_PROP_CURSORBLINK) own.m_engine->blinks = value->boolean;
        if (prop == VTERM_PROP_CURSORSHAPE) {
            // A blinking block is what libvterm starts with, and what "as usual" means to it.
            own.m_caret_shape = value->number == VTERM_PROP_CURSORSHAPE_BAR_LEFT ? Caret::Shape::bar
                : value->number == VTERM_PROP_CURSORSHAPE_UNDERLINE            ? Caret::Shape::under
                : own.m_engine->blinks                                        ? Caret::Shape::usual
                                                                              : Caret::Shape::block;
        }
        return 1;
    }

    static int row_leaves(int columns, const VTermScreenCell* cells, bool continues, void* to) {
        while (columns > 0 && is_empty(cells[columns - 1])) --columns; // most rows are short
        Line line;
        line.cells.reserve(static_cast<std::size_t>(columns));
        for (int cell = 0; cell < columns; ++cell) add_cell(line, cells[cell]);
        line.continues = continues;
        of(to).m_history.add(std::move(line));
        return 1;
    }

    static int row_returns(int columns, VTermScreenCell* cells, void* to) {
        Screen& own = of(to);
        const Line* newest = own.m_history.newest();
        if (!newest) return 0;
        // It would lose its end, or the other parts of its line.
        if (static_cast<int>(newest->cells.size()) > own.m_engine->widest_back) return 0;
        if (own.m_engine->whole_back && newest->continues) return 0;
        const int answer = newest->continues ? 2 : 1;
        UsualColours usual{};
        vterm_state_get_default_colors(own.m_engine->state, &usual.letters, &usual.behind);
        to_cells(*own.m_history.take(), usual, columns, cells);
        return answer;
    }

    static int history_cleared(void* to) {
        of(to).m_history.clear();
        return 1;
    }

    static int unknown_command(int command, VTermStringFragment part, void* to) {
        if (command != 4 && (command < 10 || command > 12)) return 0;
        std::string& question = of(to).m_engine->question;
        if (part.initial) question.clear();
        if (question.size() + part.len > kLongestQuestion) return 1; // no colours, just a lot of text
        question.append(part.str, part.len);
        if (part.final) of(to).answer_colours(command, question);
        return 1;
    }
};

Screen::Screen(Size size, int most_rows) : m_engine(std::make_unique<Engine>()), m_history(most_rows), m_size(size) {
    static constexpr VTermScreenCallbacks callbacks{
        .damage = nullptr, .moverect = nullptr, .movecursor = nullptr, .settermprop = &Engine::property, .bell = &Engine::bell,
        .resize = nullptr, .sb_pushline = nullptr, .sb_popline = &Engine::row_returns, .sb_clear = &Engine::history_cleared,
        .sb_pushline4 = &Engine::row_leaves};
    static constexpr VTermStateFallbacks fallbacks{.control = nullptr, .csi = nullptr, .osc = &Engine::unknown_command,
        .dcs = nullptr, .apc = nullptr, .pm = nullptr, .sos = nullptr};
    Engine& engine = *m_engine;
    engine.term = vterm_new(size.rows, size.columns);
    vterm_set_utf8(engine.term, 1);
    vterm_output_set_callback(engine.term, &Engine::output, this);
    engine.state = vterm_obtain_state(engine.term);
    engine.screen = vterm_obtain_screen(engine.term);
    vterm_screen_set_callbacks(engine.screen, &callbacks, this);
    vterm_screen_callbacks_has_pushline4(engine.screen);
    vterm_screen_set_unrecognised_fallbacks(engine.screen, &fallbacks, this);
    vterm_screen_enable_altscreen(engine.screen, 1);
    vterm_screen_enable_reflow(engine.screen, true);
    vterm_screen_set_damage_merge(engine.screen, VTERM_DAMAGE_SCREEN); // nobody listens
    vterm_screen_reset(engine.screen, 1);
}

Screen::~Screen() = default;

void Screen::feed(std::string_view bytes) {
    vterm_input_write(m_engine->term, bytes.data(), bytes.size());
    ++m_changes;
}

std::string Screen::take_answers() { return std::exchange(m_answers, {}); }

bool Screen::take_bell() { return std::exchange(m_bell, false); }

int Screen::rows_above() const {
    constexpr int kMost = 200; // nobody sees where a line breaks that fills the screen several times
    // What a program like vim shows has nothing above it.
    bool goes_on = !m_full_screen && vterm_state_get_lineinfo(m_engine->state, 0)->continuation;
    int out = 0;
    for (std::int64_t number = m_history.end() - 1; goes_on && number >= m_history.first(); --number) {
        if (++out > kMost) return 0;
        goes_on = m_history.row(number).continues;
    }
    return out;
}

int Screen::free_rows() const {
    const std::int64_t end = end_row();
    std::int64_t used = end;
    while (used > caret().row + 1 && row(used - 1).cells.empty()) --used;
    return static_cast<int>(end - used);
}

void Screen::set_rows(int rows) {
    m_engine->whole_back = false;
    m_engine->widest_back = m_size.columns;
    if (rows != m_size.rows) vterm_set_size(m_engine->term, rows, m_size.columns);
    m_size.rows = rows;
}

std::int64_t Screen::resize(Size size, std::int64_t follow) {
    size = {std::max(size.columns, 2), std::max(size.rows, 1)};
    if (size == m_size) return follow;
    if (size.columns != m_size.columns) {
        const int were_free = free_rows();
        // A line that began above the screen comes back to it for this moment. In
        // two halves it could not be joined, and it would stay broken there.
        set_rows(m_size.rows + rows_above());
        // Before the height, which moves rows between the screen and the
        // history: while the width changes, both have rows of the old one.
        m_engine->whole_back = true;
        m_engine->widest_back = std::min(m_size.columns, size.columns);
        const std::int64_t top = screen_row();
        vterm_set_size(m_engine->term, m_size.rows, size.columns);
        const bool some_left = screen_row() > top;
        follow = m_history.set_columns(m_size.columns, size.columns, follow);
        m_size.columns = size.columns;
        // Lines that need fewer rows now leave room at the end, and so does one that
        // left whole though a part of it still fits. Older rows come down into it.
        // Not into what was free before: somebody may have emptied the screen.
        set_rows(m_size.rows - std::max(0, free_rows() - (some_left ? 0 : were_free)));
    }
    set_rows(size.rows);
    ++m_changes;
    return std::max(follow, first_row()); // the history may have lost it
}

std::int64_t Screen::resize_at_prompt(Size size, std::int64_t follow) {
    vterm_screen_keep_cursor_line(m_engine->screen, true);
    follow = resize(size, follow);
    vterm_screen_keep_cursor_line(m_engine->screen, false);
    return follow;
}

void Screen::clear() {
    const Caret now = caret();
    const auto above = now.row - screen_row();
    // Moves the row with the caret to the top. Programs keep theirs as it was.
    if (above > 0 && !m_full_screen) {
        feed("\x1b[" + std::to_string(above) + "S\x1b[1;" + std::to_string(now.cell + 1) + "H");
    }
    m_history.clear();
    ++m_changes;
}

Line Screen::row(std::int64_t number) const {
    if (number < m_history.first() || number >= end_row()) return {};
    if (number < m_history.end()) return m_history.row(number);
    Line out;
    out.cells.reserve(static_cast<std::size_t>(m_size.columns));
    VTermPos place{static_cast<int>(number - m_history.end()), 0};
    for (; place.col < m_size.columns; ++place.col) {
        VTermScreenCell cell{};
        vterm_screen_get_cell(m_engine->screen, place, &cell);
        add_cell(out, cell);
    }
    trim(out);
    out.continues = vterm_state_get_lineinfo(m_engine->state, place.row)->continuation;
    return out;
}

Caret Screen::caret() const {
    VTermPos place{};
    vterm_state_get_cursorpos(m_engine->state, &place);
    return {screen_row() + place.row, std::min(place.col, m_size.columns - 1), m_caret_shape, m_caret_shown};
}

bool Screen::key(int key, int mods) {
    VTerm* term = m_engine->term;
    const bool ctrl = mods & keys::kCtrl;
    const std::string escape = mods & keys::kAlt ? "\x1b" : ""; // Alt is said with this in front
    // Shells do not know the codes for Shift+Enter and its like: they would
    // print them. So those keys do here what they do without Shift.
    if (key == keys::kEnter || key == keys::kNumberPadEnter) {
        m_answers += escape;
        vterm_keyboard_key(term, VTERM_KEY_ENTER, VTERM_MOD_NONE);
    } else if (key == keys::kTab) {
        vterm_keyboard_key(term, VTERM_KEY_TAB, engine_mods(mods & keys::kShift));
    } else if (key == keys::kEscape) {
        m_answers += escape + "\x1b";
    } else if (key == keys::kBackspace) {
        m_answers += escape + (!ctrl ? "\x7f" : m_full_screen ? "\x08" : "\x17"); // Ctrl: the word before the caret
    } else if (key == keys::kDelete && ctrl && !m_full_screen) {
        m_answers += "\x1b" "d"; // the word behind it
    } else if (const VTermKey known = engine_key(key); known != VTERM_KEY_NONE) {
        vterm_keyboard_key(term, known, engine_mods(mods));
    } else {
        return false;
    }
    return true;
}

void Screen::sign(char32_t sign, int mods) {
    if (mods & keys::kAlt) m_answers += '\x1b';
    if (mods & keys::kCtrl) {
        if (const auto code = control_code(sign)) m_answers += *code;
        return;
    }
    vterm_keyboard_unichar(m_engine->term, sign, VTERM_MOD_NONE);
}

std::string as_typed(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char byte = text[i];
        // The Enter key sends \r, so a pasted line has to end like that too.
        if (byte == '\n') out += i > 0 && text[i - 1] == '\r' ? "" : "\r";
        // The codes of Escape, Ctrl+C and others could end the paste early,
        // and what stands behind them would be typed, with Enter.
        else if (byte == '\t' || byte == '\r' || (static_cast<unsigned char>(byte) >= 0x20 && byte != '\x7f')) out += byte;
    }
    return out;
}

void Screen::paste(std::string_view text) {
    vterm_keyboard_start_paste(m_engine->term);
    m_answers += as_typed(text);
    vterm_keyboard_end_paste(m_engine->term);
}

void Screen::focus(bool on) { on ? vterm_state_focus_in(m_engine->state) : vterm_state_focus_out(m_engine->state); }

void Screen::mouse_moved(int row, int cell, int mods) {
    vterm_mouse_move(m_engine->term, std::clamp(row, 0, m_size.rows - 1), std::clamp(cell, 0, m_size.columns - 1), engine_mods(mods));
}

void Screen::mouse_pressed(int button, bool down, int mods) { vterm_mouse_button(m_engine->term, button, down, engine_mods(mods)); }

// "?" asks for a colour. Number 4 asks for the numbered ones: "7;?" or "7;?;8;?".
void Screen::answer_colours(int question, std::string_view words) {
    const auto answer = [this](const std::string& name, int number) {
        const Colour exact = colour(number);
        char text[64];
        std::snprintf(text, sizeof text, "rgb:%02x%02x/%02x%02x/%02x%02x\x1b\\", exact.red, exact.red, exact.green, exact.green, exact.blue, exact.blue);
        m_answers += "\x1b]" + name + ";" + text;
    };
    if (!colour) return;
    if (question != 4) {
        if (words == "?") answer(std::to_string(question), kLetters + question - 10);
        return;
    }
    while (!words.empty()) {
        int number = -1;
        const auto [end, error] = std::from_chars(words.data(), words.data() + words.size(), number);
        const std::string_view rest(end, static_cast<std::size_t>(words.data() + words.size() - end));
        if (error != std::errc{} || !rest.starts_with(";?") || number < 0 || number > 255) return;
        answer("4;" + std::to_string(number), number);
        words = rest.substr(std::min<std::size_t>(3, rest.size()));
    }
}

} // namespace guoi::terminal
