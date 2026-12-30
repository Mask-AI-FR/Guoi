#include "keys/keys.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <utility>

namespace guoi::keys {

namespace {

struct Named {
    std::string_view name;
    int key;
    std::string_view shown;
};

constexpr std::array<Named, 16> kNamed = {{
    {"escape", kEscape, "Esc"}, {"enter", kEnter, "Enter"}, {"tab", kTab, "Tab"},
    {"backspace", kBackspace, "Backspace"}, {"insert", kInsert, "Ins"}, {"delete", kDelete, "Del"},
    {"right", kRight, "→"}, {"left", kLeft, "←"}, {"down", kDown, "↓"}, {"up", kUp, "↑"},
    {"pageup", kPageUp, "Page Up"}, {"pagedown", kPageDown, "Page Down"}, {"home", kHome, "Home"},
    {"end", kEnd, "End"}, {"space", ' ', "Space"}, {"esc", kEscape, "Esc"},
}};

constexpr std::array<std::pair<std::string_view, int>, 4> kMods = {{
    {"ctrl", kCtrl}, {"alt", kAlt}, {"shift", kShift}, {"super", kSuper}}};

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

// "f5" is 5; 0 when the name is none of F1 to F12.
int function_key(const std::string& name) {
    const auto is_digit = [](unsigned char c) { return std::isdigit(c) != 0; };
    if (!name.starts_with('f') || name.size() < 2 || name.size() > 3 || !std::all_of(name.begin() + 1, name.end(), is_digit)) return 0;
    const int number = std::stoi(name.substr(1));
    return number <= 12 ? number : 0;
}

bool set_key(Chord& chord, const std::string& name) {
    for (const Named& named : kNamed) {
        if (named.name == name) return (chord.key = named.key, true);
    }
    if (name.size() == 1) {
        const char c = name.front();
        if (std::isalpha(static_cast<unsigned char>(c))) return (chord.key = std::toupper(static_cast<unsigned char>(c)), true);
        if (std::isdigit(static_cast<unsigned char>(c))) return (chord.key = c, true);
        if (std::ispunct(static_cast<unsigned char>(c))) return (chord.sign = static_cast<char32_t>(c), true);
        return false;
    }
    const int number = function_key(name);
    if (number == 0) return false;
    chord.key = kF1 + number - 1;
    return true;
}

// The keys of the number pad have numbers of their own. For a shortcut a '+' is
// a '+', wherever it is; on a French keyboard the one on the pad is the only one
// that needs no Shift.
int without_number_pad(int key) {
    if (key >= kNumberPad0 && key <= kNumberPad9) return '0' + key - kNumberPad0;
    switch (key) {
    case kNumberPadDivide: return '/';
    case kNumberPadMinus: return '-';
    case kNumberPadPlus: return '+';
    case kNumberPadEnter: return kEnter;
    default: return key;
    }
}

} // namespace

std::optional<Chord> parse(std::string_view text) {
    Chord chord;
    std::string rest = lower(text);
    for (bool found = true; found;) {
        found = false;
        for (const auto& [name, mod] : kMods) {
            if (rest.starts_with(name) && rest.size() > name.size() + 1 && rest[name.size()] == '+') {
                chord.mods |= mod;
                rest.erase(0, name.size() + 1);
                found = true;
            }
        }
    }
    if (rest.empty() || !set_key(chord, rest)) return std::nullopt;
    return chord;
}

std::string shown(const Chord& chord) {
    std::string out;
    if (chord.mods & kCtrl) out += "Ctrl ";
    if (chord.mods & kAlt) out += "Alt ";
    if (chord.mods & kShift) out += "Shift ";
    if (chord.mods & kSuper) out += "Super ";
    if (chord.sign) return out + static_cast<char>(chord.sign);
    for (const Named& named : kNamed) {
        if (named.key == chord.key) return out + std::string(named.shown);
    }
    if (chord.key >= kF1 && chord.key <= kF12) return out + "F" + std::to_string(chord.key - kF1 + 1);
    return out + static_cast<char>(chord.key);
}

std::string written(const Chord& chord) {
    std::string out;
    for (const auto& [name, mod] : {std::pair{"Ctrl+", kCtrl}, std::pair{"Alt+", kAlt}, std::pair{"Shift+", kShift}, std::pair{"Super+", kSuper}}) {
        if (chord.mods & mod) out += name;
    }
    if (chord.sign) return out + static_cast<char>(chord.sign);
    for (const Named& named : kNamed) {
        if (named.key != chord.key) continue;
        std::string name(named.name);
        name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));
        return out + (name.starts_with("Page") ? (chord.key == kPageUp ? "PageUp" : "PageDown") : name);
    }
    if (chord.key >= kF1 && chord.key <= kF12) return out + "F" + std::to_string(chord.key - kF1 + 1);
    return out + static_cast<char>(chord.key);
}

bool matches(const Chord& chord, const bamboo::GlobalKeyEvent& event) {
    const int mods = event.mods & (kShift | kCtrl | kAlt | kSuper);
    if (mods != chord.mods) return false;
    const int key = without_number_pad(event.key);
    if (chord.sign) {
        if (event.label == chord.sign) return true;
        // The key a US keyboard has there. On a French one '-' is on the 6.
        return event.label == 0 && key == static_cast<int>(chord.sign);
    }
    return key == chord.key;
}

std::vector<Chord> chords(std::initializer_list<std::string_view> texts) {
    std::vector<Chord> out;
    for (const std::string_view text : texts) {
        if (const auto chord = parse(text)) out.push_back(*chord);
    }
    return out;
}

namespace {

// Terminals have always kept these for themselves, so no program waits for
// them: Ctrl and Shift with a letter or a sign, and Ctrl with Tab or one of a
// few signs. Ctrl with a letter, Alt and the F keys belong to the programs.
bool no_program_needs(const Chord& chord) {
    const bool letter_or_digit = chord.key >= '0' && chord.key <= 'Z';
    if (chord.mods == (kCtrl | kShift)) return chord.sign != 0 || letter_or_digit || chord.key == kTab;
    if (chord.mods != kCtrl) return false;
    if (chord.sign != 0) return chord.sign < 0x80 && std::string_view(",;.+=-").find(static_cast<char>(chord.sign)) != std::string_view::npos;
    return chord.key == kTab || chord.key == '0';
}

// Many keyboards have '/' only with Shift and tell us its key by what is printed
// below: ':' on a French one, 7 on a German, Spanish or Italian one. Who reads
// "Ctrl /" there presses Ctrl, Shift and that key.
bool matches_slash_with_shift(const Chord& chord, const bamboo::GlobalKeyEvent& event) {
    const int mods = event.mods & (kShift | kCtrl | kAlt | kSuper);
    return chord.sign == U'/' && mods == (chord.mods | kShift) && (event.label == U':' || event.label == U'7');
}

bool works_there(Focus focus, const Chord& chord, Holder holder) {
    const bool in_terminal = holder == Holder::terminal || holder == Holder::program;
    switch (focus) {
    case Focus::everywhere: return true;
    case Focus::any: return !in_terminal || no_program_needs(chord);
    case Focus::prompt: return holder != Holder::program || no_program_needs(chord);
    case Focus::code: return holder == Holder::code;
    case Focus::terminal: return in_terminal;
    }
    return false;
}

} // namespace

const Command* find(const std::vector<Command>& commands, const bamboo::GlobalKeyEvent& event, Holder holder) {
    // Exactly these keys come first: somebody may have chosen them for something else.
    for (const auto fits : {matches, matches_slash_with_shift}) {
        for (const Command& command : commands) {
            const bool meant = std::ranges::any_of(command.chords, [&](const Chord& chord) { return fits(chord, event) && works_there(command.focus, chord, holder); });
            if (meant && (!command.enabled || command.enabled())) return &command;
        }
    }
    return nullptr;
}

} // namespace guoi::keys
