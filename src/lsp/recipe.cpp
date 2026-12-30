#include "lsp/recipe.hpp"

#include "platform/files.hpp"
#include "platform/process.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <mutex>
#include <numeric>

namespace guoi::lsp {

namespace {

constexpr std::string_view kHome = "{home}";

std::vector<std::string> texts(const json::Value& value) {
    std::vector<std::string> out;
    for (const json::Value& item : value.items()) {
        if (item.is_string()) out.push_back(item.as_string());
    }
    return out;
}

// A name that is safe as the name of a folder.
bool is_simple_name(std::string_view name) {
    return !name.empty() && name.front() != '.' && std::all_of(name.begin(), name.end(), [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_' || c == '.' || c == '+';
    });
}

bool is_fingerprint(std::string_view text) {
    return text.size() == 64 && std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// Relative, and without a way up.
bool stays_inside(const std::filesystem::path& path) {
    return path.is_relative() && std::none_of(path.begin(), path.end(), [](const std::filesystem::path& part) { return part == ".."; });
}

std::optional<Download::Pack> pack_of(const json::Value& entry) {
    const std::string& pack = entry["pack"].as_string();
    if (pack == "tar") return Download::Pack::tar;
    if (pack == "zip") return Download::Pack::zip;
    if (pack == "gzip") return Download::Pack::gzip;
    if (pack == "none") return Download::Pack::none;
    return std::nullopt;
}

std::optional<Download> read_download(const json::Value& entry) {
    Download out;
    out.url = entry["url"].as_string();
    out.sha256 = entry["sha256"].as_string();
    out.bytes = static_cast<std::uint64_t>(std::max<std::int64_t>(0, entry["bytes"].as_int()));
    out.into = entry["into"].as_string();
    out.strip = static_cast<int>(std::clamp<std::int64_t>(entry["strip"].as_int(), 0, 9));
    const auto pack = pack_of(entry);
    if (!pack || !out.url.starts_with("https://") || !is_fingerprint(out.sha256) || out.bytes == 0 || !stays_inside(out.into)) return std::nullopt;
    out.pack = *pack;
    return out;
}

// "java 21"
Need read_need(const std::string& text) {
    const std::size_t space = text.find(' ');
    if (space == std::string::npos) return {text, 0};
    return {text.substr(0, space), std::atoi(text.c_str() + space + 1)};
}

// One download can hold several servers: the others then only name the first.
void share_install(const std::vector<Recipe>& known, const std::string& id, Recipe& recipe) {
    const auto found = std::find_if(known.begin(), known.end(), [&id](const Recipe& one) { return one.id == id; });
    if (found == known.end()) return;
    recipe.version = found->version;
    recipe.from = found->from;
    recipe.home = found->home;
    recipe.needs = found->needs;
    recipe.downloads = found->downloads;
    recipe.build = found->build;
}

// All or nothing: with a part missing the server would not start.
void read_install(const json::Value& install, Recipe& recipe) {
    recipe.version = install["version"].as_string();
    recipe.from = install["from"].as_string();
    for (const std::string& need : texts(install["needs"])) recipe.needs.push_back(read_need(need));
    recipe.build = texts(install["build"]);
    for (const json::Value& entry : install["downloads"].items()) {
        const std::optional<Download> download = read_download(entry);
        if (!download) {
            recipe.downloads.clear();
            return;
        }
        recipe.downloads.push_back(*download);
    }
}

// The first number a program tells about itself, 0 when it tells none.
int told_version(const std::string& program) {
    platform::Command command;
    command.words = {program, "--version"};
    command.environment = {kNoReports};
    const platform::Finished finished = platform::run(command, 10);
    const std::size_t digit = finished.output.find_first_of("0123456789");
    return finished.code == 0 && digit != std::string::npos ? std::atoi(finished.output.c_str() + digit) : 0;
}

// Asked once for each program as it is on the disk now: Java takes a moment to
// answer, and ten servers may need the same Node.js.
int version_of(const std::string& program) {
    struct Known {
        std::filesystem::file_time_type changed;
        int version = 0;
    };
    static std::mutex mutex;
    static std::map<std::string, Known> known;
    std::error_code error; // then it is asked again each time
    const auto changed = std::filesystem::last_write_time(program, error);
    const std::lock_guard lock(mutex);
    const auto found = known.find(program);
    if (!error && found != known.end() && found->second.changed == changed) return found->second.version;
    const int version = told_version(program);
    known[program] = {changed, version};
    return version;
}

std::string name_for_people(const std::string& program) {
    static const std::map<std::string, std::string, std::less<>> names = {{"node", "Node.js"}, {"java", "Java"}, {"go", "Go"}, {"dotnet", ".NET"}, {"php", "PHP"}};
    const auto found = names.find(program);
    return found == names.end() ? program : found->second;
}

std::string replaced(std::string text, const std::string& home) {
    for (std::size_t at = text.find(kHome); at != std::string::npos; at = text.find(kHome, at + home.size())) text.replace(at, kHome.size(), home);
    return text;
}

bool is_inside(const std::filesystem::path& path, const std::filesystem::path& folder) {
    std::error_code error; // an unreadable path is taken as it is written
    const auto real_path = std::filesystem::weakly_canonical(path, error);
    const auto real_folder = std::filesystem::weakly_canonical(folder, error);
    const auto [end, rest] = std::mismatch(real_folder.begin(), real_folder.end(), real_path.begin(), real_path.end());
    return end == real_folder.end() && !real_folder.empty() && real_folder != real_folder.root_path();
}

} // namespace

std::uint64_t Recipe::download_size() const {
    return std::accumulate(downloads.begin(), downloads.end(), std::uint64_t{0}, [](std::uint64_t sum, const Download& one) { return sum + one.bytes; });
}

std::vector<Recipe> read_recipes(const std::filesystem::path& file) {
    std::vector<Recipe> out;
    const auto bytes = platform::read_file(file, 16u << 20);
    const std::optional<json::Value> all = bytes ? json::parse(*bytes) : std::nullopt;
    if (!all) return out; // no smart help is better than no editor
    for (const json::Value& entry : (*all)["servers"].items()) {
        Recipe recipe;
        recipe.id = entry["id"].as_string();
        recipe.name = entry["name"].as_string();
        recipe.languages = texts(entry["languages"]);
        recipe.program = texts(entry["program"]);
        recipe.own = texts(entry["own"]);
        recipe.roots = texts(entry["roots"]);
        recipe.options = entry["options"];
        recipe.settings = entry["settings"];
        recipe.elsewhere = entry["elsewhere"].as_string();
        recipe.runs = entry["runs"].as_string();
        recipe.note = entry["note"].as_string();
        recipe.home = recipe.id;
        if (entry["install"].is_string()) share_install(out, entry["install"].as_string(), recipe);
        else read_install(entry["install"], recipe);
        const bool useful = !recipe.program.empty() || (recipe.can_install() && !recipe.own.empty());
        if (is_simple_name(recipe.id) && !recipe.name.empty() && !recipe.languages.empty() && useful) out.push_back(std::move(recipe));
    }
    return out;
}

const std::vector<Recipe>& recipes() {
    static const std::vector<Recipe> all = read_recipes(platform::resource_folder() / "languages" / "servers.json");
    return all;
}

const Recipe* recipe_for(const std::vector<Recipe>& all, const syntax::Language& language) {
    const auto found = std::find_if(all.begin(), all.end(), [&language](const Recipe& recipe) {
        return std::find(recipe.languages.begin(), recipe.languages.end(), language.id) != recipe.languages.end();
    });
    return found == all.end() ? nullptr : &*found;
}

std::filesystem::path home_of(const Recipe& recipe) {
    // With the version in its name, a newer Guoi sees that its server is not there yet.
    return platform::data_folder() / "servers" / (recipe.version.empty() ? recipe.home : recipe.home + "-" + recipe.version);
}

std::string missing_need(const Recipe& recipe) {
    for (const Need& need : recipe.needs) {
        const std::string program = platform::find_program(need.program);
        if (!program.empty() && (need.version == 0 || version_of(program) >= need.version)) continue;
        return name_for_people(need.program) + (need.version == 0 ? "" : " " + std::to_string(need.version) + " or newer");
    }
    return {};
}

std::optional<Launch> find_server(const Recipe& recipe, const std::filesystem::path& project) {
    const std::filesystem::path home = home_of(recipe);
    std::error_code error; // counts as not there
    if (!recipe.own.empty() && std::filesystem::is_directory(home, error)) {
        Launch out;
        out.home = home.string();
        for (const std::string& word : recipe.own) out.words.push_back(replaced(word, out.home));
        out.words.front() = platform::find_program(out.words.front());
        if (!out.words.front().empty() && !is_inside(out.words.front(), project)) return out;
    }
    if (recipe.program.empty()) return std::nullopt;
    const std::string found = platform::find_program(recipe.program.front());
    if (found.empty() || is_inside(found, project)) return std::nullopt;
    Launch out;
    out.words = recipe.program;
    out.words.front() = found;
    return out;
}

json::Value with_home(const json::Value& value, const std::string& home) {
    if (value.is_string()) return replaced(value.as_string(), home);
    if (value.is_array()) {
        json::Array out;
        for (const json::Value& item : value.items()) out.push_back(with_home(item, home));
        return out;
    }
    if (value.is_object()) {
        json::Object out;
        for (const auto& [key, item] : value.members()) out.emplace_back(key, with_home(item, home));
        return out;
    }
    return value;
}

} // namespace guoi::lsp
