#include "syntax/language.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <array>
#include <tuple>
#include <utility>

namespace guoi::syntax {

namespace {

constexpr std::string_view kPlainText = "plaintext";

// "config.yaml.example", "page.html.j2", "config.h.in": a copy to start from
// is written like the file it becomes.
constexpr auto kCopies = std::to_array<std::string_view>({".bak",    ".ctmpl", ".default", ".dist",   ".ejs", ".erb",      ".example", ".gotmpl",
                                                          ".hbs",    ".in",    ".j2",      ".jinja",  ".jinja2", ".mako",  ".mustache", ".old",
                                                          ".orig",   ".sample", ".template", ".tftpl", ".tmpl", ".tpl"});

std::vector<std::string> list(const json::Value& value) {
    std::vector<std::string> out;
    for (const json::Value& item : value.items()) out.push_back(item.as_string());
    return out;
}

std::vector<std::string> words(std::string_view text) {
    std::vector<std::string> out;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find(' '), text.size());
        if (end > 0) out.emplace_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return out;
}

// Where something begins and ends: ["/*", "*/"].
std::pair<std::string, std::string> ends(const json::Value& value) {
    const json::Array& signs = value.items();
    if (signs.size() != 2) return {};
    return {signs[0].as_string(), signs[1].as_string()};
}

Language read_language(const json::Value& entry) {
    Language out;
    out.id = entry["id"].as_string();
    out.name = entry["name"].as_string();
    out.parser = entry["parser"].as_string();
    out.endings = list(entry["endings"]);
    out.file_names = list(entry["files"]);
    out.programs = list(entry["programs"]);
    out.starts = list(entry["starts"]);
    out.paths = list(entry["paths"]);
    out.headers = list(entry["header"]);
    out.line_comment = entry["comment"].as_string();
    out.first_comment = entry["first"].as_string();
    std::tie(out.block_open, out.block_close) = ends(entry["block"]);
    std::tie(out.text_open, out.text_close) = ends(entry["long"]);
    if (entry.has("quotes")) out.quotes = entry["quotes"].as_string();
    out.indent = static_cast<int>(std::clamp<std::int64_t>(entry["indent"].as_int(4), 1, 16));
    out.tabs = entry["tabs"].as_bool();
    out.any_case = entry["any_case"].as_bool();
    out.slots = entry["slots"].as_bool();
    out.calls = entry["calls"].as_bool();
    out.types = entry["types"].as_bool();
    out.decorators = entry["decorators"].as_bool();
    out.commands = entry["commands"].as_bool();
    out.keywords = words(entry["keywords"].as_string());
    out.defines = words(entry["defines"].as_string());
    return out;
}

// Without its list the app still opens and saves every file, only without
// colours. That is better than not starting, so a broken list is no error here;
// a test reads the real one.
std::vector<Language> read_languages() {
    std::vector<Language> out;
    const auto file = platform::read_file(platform::resource_folder() / "languages" / "languages.json");
    if (file) {
        const auto parsed = json::parse(*file);
        for (const json::Value& entry : parsed ? parsed->items() : json::Array{}) {
            if (!entry["id"].as_string().empty()) out.push_back(read_language(entry));
        }
    }
    if (out.empty() || out.front().id != kPlainText) {
        Language plain;
        plain.id = kPlainText;
        plain.name = "Plain text";
        out.insert(out.begin(), std::move(plain));
    }
    return out;
}

bool starts_with_one_of(std::string_view first_line, const std::vector<std::string>& starts) {
    const std::string line = lower_case(first_line);
    return std::ranges::any_of(starts, [&](const std::string& start) { return line.starts_with(lower_case(start)); });
}

// ".d.ts" wins over ".ts". When several languages share an ending, the first
// line decides, and without a hint there the first language of the list.
const Language* by_ending(std::string_view file_name, std::string_view first_line) {
    const std::string name = lower_case(file_name);
    const Language* best = nullptr;
    std::size_t longest = 0;
    for (const Language& language : languages()) {
        for (const std::string& ending : language.endings) {
            if (ending.size() < longest || !name.ends_with(lower_case(ending))) continue;
            const bool tells = starts_with_one_of(first_line, language.starts) || starts_with_one_of(first_line, language.headers);
            if (ending.size() == longest && !tells) continue;
            best = &language;
            longest = ending.size();
        }
    }
    return best;
}

// "Dockerfile", and with `with_more` also "Dockerfile.dev" and ".env.local".
const Language* by_name(std::string_view file_name, bool with_more) {
    for (const Language& language : languages()) {
        for (const std::string& known : language.file_names) {
            if (file_name == known) return &language;
            if (with_more && file_name.starts_with(known + ".")) return &language;
        }
    }
    return nullptr;
}

const Language* by_copied_name(std::string_view file_name, std::string_view first_line) {
    const auto ending = std::ranges::find_if(kCopies, [&](std::string_view copy) { return file_name.ends_with(copy); });
    if (ending == kCopies.end()) return nullptr;
    file_name.remove_suffix(ending->size());
    const Language* const found = by_name(file_name, false);
    return found ? found : by_ending(file_name, first_line);
}

// "python3" out of "#!/usr/bin/env -S python3 -u".
std::string_view program_of(std::string_view first_line) {
    if (!first_line.starts_with("#!")) return {};
    first_line.remove_prefix(2);
    while (!first_line.empty()) {
        first_line.remove_prefix(std::min(first_line.find_first_not_of(" \t"), first_line.size()));
        std::string_view word = first_line.substr(0, first_line.find_first_of(" \t\r"));
        first_line.remove_prefix(word.size());
        const bool is_path = word.find('/') != std::string_view::npos;
        if (is_path) word.remove_prefix(word.rfind('/') + 1);
        const bool is_option = word.starts_with("-") || word.find('=') != std::string_view::npos;
        if (!word.empty() && word != "env" && !is_option) return word;
        if (word.empty() && !is_path) return {};
    }
    return {};
}

const Language* by_first_line(std::string_view first_line) {
    const std::string_view program = program_of(first_line);
    // "python3.12" is found as "python".
    const std::string_view plain = program.substr(0, program.find_last_not_of("0123456789.") + 1);
    for (const Language& language : languages()) {
        const bool runs = std::ranges::any_of(language.programs, [&](const std::string& known) {
            return !program.empty() && (known == program || known == plain);
        });
        if (runs || starts_with_one_of(first_line, language.headers)) return &language;
    }
    return nullptr;
}

} // namespace

const std::vector<Language>& languages() {
    static const std::vector<Language> all = read_languages();
    return all;
}

const Language& plain_text() { return languages().front(); }

std::string lower_case(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    return out;
}

const Language& language_for(const std::filesystem::path& path, std::string_view first_line) {
    const std::string name = path.filename().string();
    if (const Language* found = by_name(name, false)) return *found;
    if (const Language* found = by_copied_name(name, first_line)) return *found;
    if (const Language* found = by_ending(name, first_line)) return *found;
    if (const Language* found = by_first_line(first_line)) return *found;
    if (const Language* found = by_name(name, true)) return *found;
    return plain_text();
}

const Language& language_by_id(std::string_view id) {
    for (const Language& language : languages()) {
        if (language.id == id) return language;
    }
    return plain_text();
}

} // namespace guoi::syntax
