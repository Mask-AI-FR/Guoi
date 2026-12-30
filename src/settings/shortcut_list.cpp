#include "settings/shortcut_list.hpp"

#include "settings/settings.hpp"
#include "settings/settings_file.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace guoi::settings {

namespace {

constexpr int kFirstHeldKey = 340; // Shift, Ctrl, Alt, Super on both sides
constexpr int kLastHeldKey = 348;

std::string small(std::string_view text) {
    std::string out(text);
    std::ranges::transform(out, out.begin(), [](unsigned char sign) { return static_cast<char>(std::tolower(sign)); });
    return out;
}

bool fits(const ShortcutLine& line, std::string_view search) {
    std::string all = line.title;
    for (const keys::Chord& chord : line.chords) all += " " + keys::shown(chord) + " " + keys::written(chord);
    all = small(all);
    std::istringstream words{small(search)};
    for (std::string word; words >> word;) {
        if (all.find(word) == std::string::npos) return false;
    }
    return true;
}

} // namespace

std::vector<ShortcutLine> shortcut_lines(const std::vector<keys::Command>& commands, std::string_view search) {
    std::vector<ShortcutLine> out;
    for (const keys::Command& command : with_own_keys(commands)) {
        ShortcutLine line{command.id, command.title, command.chords, current().shortcuts.contains(command.id)};
        if (fits(line, search)) out.push_back(std::move(line));
    }
    std::ranges::stable_sort(out, {}, [](const ShortcutLine& line) { return small(line.title); });
    return out;
}

std::optional<keys::Chord> chord_of(const bamboo::GlobalKeyEvent& event) {
    if (event.key >= kFirstHeldKey && event.key <= kLastHeldKey) return std::nullopt;
    keys::Chord out;
    out.mods = event.mods & (keys::kShift | keys::kCtrl | keys::kAlt | keys::kSuper);
    const bool letter_or_number = (event.key >= 'A' && event.key <= 'Z') || (event.key >= '0' && event.key <= '9');
    const bool sign = !letter_or_number && event.label > U' ' && event.label < 127;
    if (sign) out.sign = event.label;
    else out.key = event.key == keys::kNumberPadEnter ? keys::kEnter : event.key;
    // A key without a name (volume, menu) could not be written into the file.
    const std::optional<keys::Chord> readable = keys::parse(keys::written(out));
    return readable && *readable == out ? readable : std::nullopt;
}

bool can_start_a_command(const keys::Chord& chord) {
    const bool function_key = chord.key >= keys::kF1 && chord.key <= keys::kF12;
    return function_key || (chord.mods & ~keys::kShift) != 0;
}

std::string owner_of(const std::vector<keys::Command>& commands, const keys::Chord& chord, std::string_view not_this) {
    for (const keys::Command& command : with_own_keys(commands)) {
        if (command.id != not_this && std::ranges::count(command.chords, chord) > 0) return command.title;
    }
    return {};
}

void give_keys(const std::vector<keys::Command>& commands, const std::string& id, const keys::Chord& chord) {
    change([&](Settings& settings) {
        for (keys::Command& command : with_own_keys(commands)) {
            if (command.id == id || std::erase(command.chords, chord) == 0) continue;
            settings.shortcuts[command.id] = text_of(command.chords);
        }
        settings.shortcuts[id] = text_of({chord});
    });
}

void take_keys_away(const std::string& id) {
    change([&](Settings& settings) { settings.shortcuts[id] = ""; });
}

void back_to_usual(const std::string& id) {
    change([&](Settings& settings) { settings.shortcuts.erase(id); });
}

} // namespace guoi::settings
