// From the text of settings.json to the choices, and back.
#pragma once

#include "settings/settings.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace guoi::settings {

struct Reading {
    Settings settings;
    std::vector<std::string> wrong; // names whose value makes no sense; they have the default
    std::string mistake;            // the file is no JSON: where and why; everything has the default
};
[[nodiscard]] Reading read_settings(std::string_view text);

// The same text with every value changed that is different in `after`. The
// rest stays as it was written. `text` must be readable.
[[nodiscard]] std::string changed_text(std::string text, const Settings& before, const Settings& after);

// The keys of one entry of "shortcuts": "Ctrl+Y Ctrl+Shift+Z". Nothing when
// one of them makes no sense; an empty text means no key at all.
[[nodiscard]] std::optional<std::vector<keys::Chord>> keys_of(std::string_view text);
[[nodiscard]] std::string text_of(const std::vector<keys::Chord>& chords);

} // namespace guoi::settings
