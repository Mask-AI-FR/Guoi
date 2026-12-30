// Keyboard shortcuts, and the commands behind them. A command is one thing the
// user can do; the menu, the shortcut and the "find a command" list all run
// the same one.
#pragma once

#include <bamboo/core/keyboard.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::keys {

// Key numbers that are not characters (the same as GLFW's).
enum Key : int {
    kEscape = 256, kEnter = 257, kTab = 258, kBackspace = 259, kInsert = 260, kDelete = 261,
    kRight = 262, kLeft = 263, kDown = 264, kUp = 265, kPageUp = 266, kPageDown = 267,
    kHome = 268, kEnd = 269, kF1 = 290, kF12 = 301,
    kNumberPad0 = 320, kNumberPad9 = 329, kNumberPadDivide = 331, kNumberPadMinus = 333, kNumberPadPlus = 334, kNumberPadEnter = 335
};

inline constexpr int kShift = int(bamboo::KeyMod::Shift);
inline constexpr int kCtrl = int(bamboo::KeyMod::Control);
inline constexpr int kAlt = int(bamboo::KeyMod::Alt);
inline constexpr int kSuper = int(bamboo::KeyMod::Super);

// One key with its modifiers, such as Ctrl+Shift+K.
struct Chord {
    int mods = 0;
    int key = 0;         // a Key, or 'A' to 'Z', '0' to '9'
    char32_t sign = 0;   // for signs such as '/': the character printed on the key
    friend bool operator==(const Chord&, const Chord&) = default;
};

// "Ctrl+Shift+K", "F12", "Alt+Up", "Ctrl+/". Nothing when it makes no sense.
[[nodiscard]] std::optional<Chord> parse(std::string_view text);
// "Ctrl Shift K", the way menus show it.
[[nodiscard]] std::string shown(const Chord& chord);
// "Ctrl+Shift+K", the way parse() reads it and a settings file keeps it.
[[nodiscard]] std::string written(const Chord& chord);
[[nodiscard]] bool matches(const Chord& chord, const bamboo::GlobalKeyEvent& event);

// Which part of the window must have the keyboard for a shortcut to work. The
// menu and the list of commands run a command whatever has the keyboard.
enum class Focus {
    any,        // everywhere; in a terminal only with keys no program there needs
    code,       // only in the code
    terminal,   // only in a terminal
    everywhere, // also in a terminal
    prompt      // also in a terminal, but not while a program such as vim fills it
};

struct Command {
    std::string id;    // "editor.comment", kept for ever: settings refer to it
    std::string title; // "Comment lines"
    std::vector<Chord> chords;
    std::function<void()> run;
    std::function<bool()> enabled; // empty = always
    Focus focus = Focus::any;
};

// What has the keyboard now. A program is one that fills a terminal (vim, nano,
// htop): there nearly every key means something of its own.
enum class Holder { code, terminal, other, program };

// The command a key press means, or nothing. Shortcuts are looked up here and
// nowhere else, so the user's own choices work for all of them.
[[nodiscard]] const Command* find(const std::vector<Command>& commands, const bamboo::GlobalKeyEvent& event, Holder holder);

// Shorthand for building the list above from texts; bad ones are left out.
[[nodiscard]] std::vector<Chord> chords(std::initializer_list<std::string_view> texts);

} // namespace guoi::keys
