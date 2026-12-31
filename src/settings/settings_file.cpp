#include "settings/settings_file.hpp"

#include "json/json.hpp"
#include "settings/member_text.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

namespace guoi::settings {

namespace {

constexpr float kSmallest = 8;
constexpr float kBiggest = 40;

constexpr const char* kNewFile = R"({
  // Your choices from the settings page. You can also write here by hand;
  // Guoi reads it again when you save, and keeps your notes.
}
)";

// One value of the file: how it gets into the settings and out of them.
struct Entry {
    std::string name;
    std::function<bool(const json::Value&, Settings&)> read; // false: it makes no sense
    std::function<json::Value(const Settings&)> write;
};

Entry yes_or_no(const char* name, bool Settings::* place) {
    return {name,
            [place](const json::Value& value, Settings& out) {
                if (value.is_bool()) out.*place = value.as_bool();
                return value.is_bool();
            },
            [place](const Settings& from) { return json::Value(from.*place); }};
}

Entry size(const char* name, float Settings::* place) {
    return {name,
            [place](const json::Value& value, Settings& out) {
                const double number = value.as_number(-1);
                if (!value.is_number() || number < kSmallest || number > kBiggest) return false;
                out.*place = static_cast<float>(number);
                return true;
            },
            [place](const Settings& from) {
                const double number = from.*place;
                return number == std::floor(number) ? json::Value(static_cast<int>(number)) : json::Value(number);
            }};
}

template <class T>
Entry one_of(const char* name, T Settings::* place, std::vector<std::pair<const char*, T>> words) {
    return {name,
            [place, words](const json::Value& value, Settings& out) {
                const auto found = std::ranges::find_if(words, [&](const auto& word) { return value.as_string() == word.first; });
                if (found == words.end()) return false;
                out.*place = found->second;
                return true;
            },
            [place, words](const Settings& from) {
                const auto found = std::ranges::find_if(words, [&](const auto& word) { return from.*place == word.second; });
                return json::Value(found == words.end() ? words.front().first : found->first);
            }};
}

Entry theme_name(const char* name, std::string Settings::* place, look::Shade wanted) {
    return {name,
            [place, wanted](const json::Value& value, Settings& out) {
                if (!value.is_string()) return false;
                const look::Theme* found = look::find_theme(value.as_string());
                if (!found || found->shade != wanted) return false;
                out.*place = found->id;
                return true;
            },
            [place](const Settings& from) { return json::Value(from.*place); }};
}

const std::vector<Entry>& entries() {
    static const std::vector<Entry> all = {
        one_of<Theme>("theme", &Settings::theme, {{"dark", Theme::dark}, {"light", Theme::light}, {"system", Theme::system}}),
        theme_name("dark_theme", &Settings::dark_theme, look::Shade::dark),
        theme_name("light_theme", &Settings::light_theme, look::Shade::light),
        size("code_size", &Settings::code_size),
        size("terminal_size", &Settings::terminal_size),
        yes_or_no("smart_help", &Settings::smart_help),
        yes_or_no("suggestions", &Settings::suggestions),
        yes_or_no("close_brackets", &Settings::close_brackets),
        yes_or_no("format_on_save", &Settings::format_on_save),
        yes_or_no("trim_on_save", &Settings::trim_on_save),
        yes_or_no("save_on_leave", &Settings::save_on_leave),
        yes_or_no("check_updates", &Settings::check_updates)};
    return all;
}

void read_shortcuts(const json::Value& value, Reading& out) {
    if (!value.is_null() && !value.is_object()) out.wrong.push_back("shortcuts");
    for (const auto& [command, keys] : value.members()) {
        if (keys.is_string() && keys_of(keys.as_string())) out.settings.shortcuts[command] = keys.as_string();
        else out.wrong.push_back("shortcuts: " + command);
    }
}

std::string place_of(std::string_view text, const json::ParseError& error) {
    const auto line = std::ranges::count(text.substr(0, std::min(error.at, text.size())), '\n') + 1;
    return "line " + std::to_string(line) + ": " + error.reason;
}

} // namespace

std::optional<std::vector<keys::Chord>> keys_of(std::string_view text) {
    std::vector<keys::Chord> out;
    std::istringstream words{std::string(text)};
    for (std::string word; words >> word;) {
        const std::optional<keys::Chord> chord = keys::parse(word);
        if (!chord) return std::nullopt;
        out.push_back(*chord);
    }
    return out;
}

std::string text_of(const std::vector<keys::Chord>& chords) {
    std::string out;
    for (const keys::Chord& chord : chords) out += (out.empty() ? "" : " ") + keys::written(chord);
    return out;
}

Reading read_settings(std::string_view text) {
    Reading out;
    if (text.find_first_not_of(" \t\r\n") == std::string_view::npos) return out;
    json::ParseError error;
    const std::optional<json::Value> file = json::parse(text, &error);
    if (!file) out.mistake = place_of(text, error);
    else if (!file->is_object()) out.mistake = "it has to start with { and end with }";
    if (!out.mistake.empty()) return out;
    for (const Entry& entry : entries()) {
        const json::Value& value = (*file)[entry.name];
        if (!value.is_null() && !entry.read(value, out.settings)) out.wrong.push_back(entry.name);
    }
    read_shortcuts((*file)["shortcuts"], out);
    return out;
}

std::string changed_text(std::string text, const Settings& before, const Settings& after) {
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) text = kNewFile;
    for (const Entry& entry : entries()) {
        const json::Value value = entry.write(after);
        if (value != entry.write(before)) text = with_value(std::move(text), {entry.name}, value);
    }
    for (const auto& [command, keys] : after.shortcuts) {
        const auto old = before.shortcuts.find(command);
        if (old == before.shortcuts.end() || old->second != keys) text = with_value(std::move(text), {"shortcuts", command}, keys);
    }
    for (const auto& [command, keys] : before.shortcuts) {
        if (!after.shortcuts.contains(command)) text = without_value(std::move(text), {"shortcuts", command});
    }
    return text;
}

} // namespace guoi::settings
