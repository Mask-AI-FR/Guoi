#include "keys/keys.hpp"

#include <algorithm>
#include <array>
#include <cctype>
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
    if (name.front() != 'f' || name.size() > 3 || !std::all_of(name.begin() + 1, name.end(), [](unsigned char c) { return std::isdigit(c); })) return false;
    const int number = std::stoi(name.substr(1));
    if (number < 1 || number > 12) return false;
    chord.key = kF1 + number - 1;
    return true;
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
    if (chord.sign) {
        if (event.label == chord.sign) return true;
        // The key a US keyboard has there. On a French one '-' is on the 6.
        return event.label == 0 && event.key == static_cast<int>(chord.sign);
    }
    if (chord.key == kEnter && event.key == kNumberPadEnter) return true;
    return event.key == chord.key;
}

std::vector<Chord> chords(std::initializer_list<std::string_view> texts) {
    std::vector<Chord> out;
    for (const std::string_view text : texts) {
        if (const auto chord = parse(text)) out.push_back(*chord);
    }
    return out;
}

const Command* find(const std::vector<Command>& commands, const bamboo::GlobalKeyEvent& event, Holder holder) {
    for (const Command& command : commands) {
        const bool here = command.focus == Focus::everywhere || (command.focus == Focus::any && holder != Holder::terminal) ||
                          (command.focus == Focus::code && holder == Holder::code);
        if (!here || (command.enabled && !command.enabled())) continue;
        for (const Chord& chord : command.chords) {
            if (matches(chord, event)) return &command;
        }
    }
    return nullptr;
}

} // namespace guoi::keys
