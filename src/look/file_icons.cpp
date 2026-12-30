#include "look/file_icons.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "syntax/language.hpp"

#include <algorithm>
#include <cctype>
#include <mutex>
#include <unordered_map>

namespace guoi::look {

namespace {

using Names = std::unordered_map<std::string, std::string>;

struct Lists {
    Names files;
    Names endings;
    Names languages;
};

struct Theme {
    Lists usual;
    Lists light; // only what looks different on a light background
};

std::string lower(std::string_view text) {
    std::string out(text);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

Names read_names(const json::Value& object) {
    Names out;
    out.reserve(object.members().size());
    for (const auto& [name, icon] : object.members()) out.emplace(lower(name), icon.as_string());
    return out;
}

Lists read_lists(const json::Value& object) {
    return {read_names(object["fileNames"]), read_names(object["fileExtensions"]), read_names(object["languageIds"])};
}

platform::fs::path icon_folder() { return platform::resource_folder() / "file-icons"; }

Theme read_theme() {
    const auto text = platform::read_file(icon_folder() / "material-icons.json", 8u << 20);
    // Fails open: without its icons the app still works, every file then
    // shows the plain line drawing of a sheet of paper.
    const auto parsed = text ? json::parse(*text) : std::nullopt;
    if (!parsed) return {};
    return {read_lists(*parsed), read_lists((*parsed)["light"])};
}

std::once_flag g_theme_read;
Theme g_theme;

const Theme& theme() {
    // The helper thread of prepare_file_icons() usually was here before. When
    // it is still reading, this waits for the rest of its few milliseconds.
    std::call_once(g_theme_read, [] { g_theme = read_theme(); });
    return g_theme;
}

const std::string* find(const Names& names, const std::string& name) {
    const auto found = names.find(name);
    return found == names.end() ? nullptr : &found->second;
}

// The light drawing when there is one. Asked at every step and not first of all:
// "pyproject.toml" is a Python file, although only ".toml" has a light drawing.
const std::string* find(Names Lists::*list, const std::string& name, Shade shade) {
    const std::string* light = shade == Shade::light ? find(theme().light.*list, name) : nullptr;
    return light ? light : find(theme().usual.*list, name);
}

} // namespace

std::string file_icon_name(std::string_view file_name, Shade shade) {
    const std::string name = lower(file_name.substr(file_name.rfind('/') + 1));
    if (const std::string* icon = find(&Lists::files, name, shade)) return *icon;
    // From the first dot on, so ".test.ts" is tried before ".ts".
    for (std::size_t dot = name.find('.'); dot != std::string::npos; dot = name.find('.', dot + 1)) {
        if (const std::string* icon = find(&Lists::endings, name.substr(dot + 1), shade)) return *icon;
    }
    const std::string language = lower(syntax::language_for(platform::fs::path(file_name)).id);
    const std::string* icon = language == "plaintext" ? nullptr : find(&Lists::languages, language, shade);
    return icon ? *icon : "file";
}

std::shared_ptr<const std::string> file_icon_svg(const std::string& icon_name) {
    static std::unordered_map<std::string, std::shared_ptr<const std::string>> read_before;
    const auto [place, is_new] = read_before.try_emplace(icon_name);
    if (is_new) {
        if (auto svg = platform::read_file(icon_folder() / (icon_name + ".svg"), 1u << 20)) {
            place->second = std::make_shared<const std::string>(std::move(*svg));
        }
    }
    return place->second;
}

void prepare_file_icons() {
    platform::in_background([] { theme(); });
}

} // namespace guoi::look
