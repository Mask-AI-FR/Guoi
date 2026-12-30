// The list of commands on the settings page: which keys each one has, and what
// happens when somebody chooses other keys. No drawing.
#pragma once

#include "keys/keys.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::settings {

struct ShortcutLine {
    std::string id;
    std::string title;
    std::vector<keys::Chord> chords;
    bool own = false; // the user has chosen them
};

// `commands` with the keys they came with. Only those that fit every word of
// `search`, in their names or their keys ("ctrl k").
[[nodiscard]] std::vector<ShortcutLine> shortcut_lines(const std::vector<keys::Command>& commands, std::string_view search);

// The keys somebody holds down now, or nothing while it is only Ctrl or Shift.
[[nodiscard]] std::optional<keys::Chord> chord_of(const bamboo::GlobalKeyEvent& event);
// A plain letter is for writing; it can not start a command.
[[nodiscard]] bool can_start_a_command(const keys::Chord& chord);

// The title of another command that has these keys; empty when they are free.
[[nodiscard]] std::string owner_of(const std::vector<keys::Command>& commands, const keys::Chord& chord, std::string_view not_this);

// These write into the settings.
void give_keys(const std::vector<keys::Command>& commands, const std::string& id, const keys::Chord& chord); // takes them from others
void take_keys_away(const std::string& id);
void back_to_usual(const std::string& id);

} // namespace guoi::settings
