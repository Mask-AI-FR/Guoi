// What Guoi remembers by itself: folders and sizes.
#include "json/json.hpp"
#include "platform/files.hpp"
#include "settings/late_file.hpp"
#include "settings/settings.hpp"

#include <algorithm>
#include <memory>

namespace guoi::settings {

namespace {

constexpr std::size_t kMostFolders = 30;

struct State {
    Remembered now;
    std::vector<std::string> known; // the folders in the file when we last saw it
    std::unique_ptr<LateFile> file;
};

// Not being able to remember a width is no reason to disturb anybody.
void ignore(const std::string&) {}

json::Value value_of(const Remembered& from) {
    json::Array folders(from.folders.begin(), from.folders.end());
    json::Array invited(from.invited.begin(), from.invited.end());
    return json::Value::object({{"folders", std::move(folders)},
                                {"width", from.width},
                                {"height", from.height},
                                {"maximized", from.maximized},
                                {"side_width", static_cast<double>(from.side_width)},
                                {"panel_height", static_cast<double>(from.panel_height)},
                                {"light_desktop", from.light_desktop},
                                {"changes_side_by_side", from.changes_side_by_side},
                                {"program_folders", from.program_folders},
                                {"invited", std::move(invited)}});
}

std::vector<std::string> words_in(const json::Value& list) {
    std::vector<std::string> out;
    for (const json::Value& words : list.items()) {
        if (!words.as_string().empty()) out.push_back(words.as_string());
    }
    return out;
}
std::vector<std::string> folders_in(const json::Value& value) { return words_in(value["folders"]); }

// A number that somebody or something spoiled must not hide the window.
Remembered read(const std::string& text) {
    Remembered out;
    const json::Value value = json::parse(text).value_or(json::Value());
    const auto number = [&](const char* name, double usual, double least, double most) {
        return static_cast<float>(std::clamp(value[name].as_number(usual), least, most));
    };
    out.folders = folders_in(value);
    out.width = static_cast<int>(number("width", out.width, 480, 16000));
    out.height = static_cast<int>(number("height", out.height, 320, 16000));
    out.maximized = value["maximized"].as_bool();
    out.side_width = number("side_width", out.side_width, 120, 2000);
    out.panel_height = number("panel_height", out.panel_height, 80, 4000);
    out.light_desktop = value["light_desktop"].as_bool();
    out.changes_side_by_side = value["changes_side_by_side"].as_bool(out.changes_side_by_side);
    out.program_folders = value["program_folders"].as_string();
    out.invited = words_in(value["invited"]);
    return out;
}

State& state() {
    static State value;
    const platform::fs::path path = platform::state_folder() / "remembered.json";
    if (!value.file || value.file->path() != path) {
        value.file = std::make_unique<LateFile>(path, ignore);
        const auto text = value.file->text();
        value.now = read(text ? *text : std::string());
        value.known = value.now.folders;
    }
    return value;
}

// Another window of Guoi may have written in the meantime: it opened other
// folders, or spoke of something. A folder that we knew and do not have any
// more was taken out: it stays out.
void take_in_other_windows(State& ours, const json::Value& there) {
    std::vector<std::string>& folders = ours.now.folders;
    for (std::string& folder : folders_in(there)) {
        const bool news = std::ranges::count(ours.known, folder) == 0 && std::ranges::count(folders, folder) == 0;
        if (news) folders.push_back(std::move(folder));
    }
    std::vector<std::string>& invited = ours.now.invited;
    for (std::string& id : words_in(there["invited"])) {
        if (std::ranges::count(invited, id) == 0) invited.push_back(std::move(id));
    }
}

} // namespace

Remembered& remembered() { return state().now; }

void save_remembered() {
    State& now = state();
    if (const auto text = now.file->text()) take_in_other_windows(now, json::parse(*text).value_or(json::Value()));
    std::vector<std::string>& folders = now.now.folders;
    if (folders.size() > kMostFolders) folders.resize(kMostFolders);
    now.known = folders;
    now.file->write(json::dump(value_of(now.now), 2) + "\n");
}

void finish_remembered() { state().file->finish(); }

} // namespace guoi::settings
