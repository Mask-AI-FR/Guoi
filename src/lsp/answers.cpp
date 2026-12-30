#include "lsp/answers.hpp"

#include "lsp/uri.hpp"
#include "platform/files.hpp"
#include "text/columns.hpp"
#include "text/encoding.hpp"

#include <algorithm>
#include <filesystem>
#include <limits>

namespace guoi::lsp {

namespace {

constexpr std::size_t kMostMarks = 1000;   // of one file: nobody reads more
constexpr std::size_t kMostPlaces = 5000;
constexpr std::size_t kLongestMessage = 4000;
constexpr std::size_t kLongestHelp = 60000;
constexpr int kMostRelated = 5; // other places one problem names
constexpr std::uintmax_t kLargestFile = 16u << 20;

editor::Mark::Level level_of(const json::Value& severity) {
    using Level = editor::Mark::Level;
    switch (severity.as_int(1)) {
    case 2: return Level::warning;
    case 3: return Level::info;
    case 4: return Level::hint;
    default: return Level::error; // 1, or not said
    }
}

void drop_all(std::string& words, std::string_view sign) {
    for (std::size_t at = words.find(sign); at != std::string::npos; at = words.find(sign, at)) words.erase(at, sign.size());
}

// The problem itself. clangd counts its repairs in it, which Guoi does not offer.
std::string message_of(const json::Value& entry) {
    std::string out = entry["message"].as_string();
    drop_all(out, " (fix available)");
    drop_all(out, " (fixes available)");
    return out;
}

// "Line 16: Candidate function not viable": the other places a problem has to do
// with, each on its own line.
std::string related_places(const json::Value& entry, const std::string& path) {
    std::string out;
    int left = kMostRelated;
    for (const json::Value& part : entry["relatedInformation"].items()) {
        const std::string& words = part["message"].as_string();
        if (words.empty()) continue;
        if (left-- == 0) break;
        const std::string place = path_of(part["location"]["uri"].as_string());
        const std::int64_t before = std::clamp<std::int64_t>(part["location"]["range"]["start"]["line"].as_int(), 0, std::numeric_limits<int>::max());
        const std::string line = std::to_string(before + 1);
        const bool here = place.empty() || place == path;
        out += "\n" + (here ? "Line " : std::filesystem::path(place).filename().string() + ", line ") + line + ": " + words;
    }
    return out;
}

// The bytes of the argument in the label. It is named by its place, counted in
// UTF-16 units, or by its words.
std::pair<int, int> argument_in(const std::string& label, const json::Value& argument) {
    if (argument.is_array() && argument.items().size() == 2) {
        const auto units = [&argument](std::size_t i) { return static_cast<int>(std::clamp<std::int64_t>(argument.items()[i].as_int(), 0, 1 << 20)); };
        const int from = text::byte_of_utf16(label, units(0));
        return {from, std::max(from, text::byte_of_utf16(label, units(1)))};
    }
    const std::string& words = argument.as_string();
    // Not in the name of the function: "count(count)".
    const std::size_t at = words.empty() ? std::string::npos : label.find(words, std::min(label.find('('), label.size() - 1));
    return at == std::string::npos ? std::pair{0, 0} : std::pair{static_cast<int>(at), static_cast<int>(at + words.size())};
}

struct FarEdits {
    std::string path;
    const json::Value* edits = nullptr;
};

std::optional<std::vector<FarEdits>> edits_by_file(const json::Value& result) {
    std::vector<FarEdits> out;
    for (const json::Value& change : result["documentChanges"].items()) {
        if (change.has("kind")) return std::nullopt; // make, rename or delete a file
        out.push_back({path_of(change["textDocument"]["uri"].as_string()), &change["edits"]});
    }
    if (out.empty()) {
        for (const auto& [uri, edits] : result["changes"].members()) out.push_back({path_of(uri), &edits});
    }
    if (std::any_of(out.begin(), out.end(), [](const FarEdits& file) { return file.path.empty(); })) return std::nullopt;
    return out;
}

} // namespace

std::string shortened(std::string text, std::size_t longest) {
    if (text.size() <= longest) return text;
    std::size_t end = longest;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
    text.resize(end);
    return text + "…";
}

const text::Text& Library::text(const std::string& path) {
    const auto [known, added] = m_texts.try_emplace(path);
    if (added) {
        // A file that cannot be read has no lines: its places become its start.
        if (const auto bytes = platform::read_file(path, kLargestFile)) known->second = text::from_bytes(*bytes).text;
    }
    return known->second;
}

std::string plain_as_markdown(std::string_view words) {
    std::string out;
    for (const char c : words) {
        if (c == '\n') {
            out += "  \n"; // a line break that stays one
            continue;
        }
        if (std::string_view("\\`*_{}[]()#+-.!|<>~&").find(c) != std::string_view::npos) out += '\\';
        out += c;
    }
    return out;
}

std::string read_markdown(const json::Value& content) {
    if (content.is_string()) return shortened(content.as_string(), kLongestHelp);
    if (content.is_array()) {
        std::string out;
        for (const json::Value& part : content.items()) {
            const std::string words = read_markdown(part);
            if (words.empty()) continue;
            if (!out.empty()) out += "\n\n";
            out += words;
        }
        return shortened(std::move(out), kLongestHelp);
    }
    std::string words = shortened(content["value"].as_string(), kLongestHelp);
    if (words.empty()) return {};
    if (content.has("language")) return "```" + content["language"].as_string() + "\n" + words + "\n```";
    return content["kind"].as_string() == "plaintext" ? plain_as_markdown(words) : words;
}

std::optional<Hover> read_hover(const json::Value& result, Places& places) {
    Hover out;
    out.markdown = read_markdown(result["contents"]);
    if (out.markdown.find_first_not_of(" \n\r\t") == std::string::npos) return std::nullopt;
    if (result["range"].is_object()) out.range = places.read_range(result["range"]);
    return out;
}

std::optional<Signature> read_signature(const json::Value& result) {
    const json::Array& all = result["signatures"].items();
    if (all.empty()) return std::nullopt;
    const auto last = static_cast<std::int64_t>(all.size()) - 1;
    const std::int64_t chosen = std::clamp<std::int64_t>(result["activeSignature"].as_int(), 0, last);
    const json::Value& one = all[static_cast<std::size_t>(chosen)];
    Signature out;
    out.label = shortened(one["label"].as_string(), kLongestMessage);
    if (out.label.empty()) return std::nullopt;
    out.number = static_cast<int>(chosen) + 1;
    out.count = static_cast<int>(all.size());
    const json::Array& arguments = one["parameters"].items();
    const json::Value& active = one.has("activeParameter") ? one["activeParameter"] : result["activeParameter"];
    const std::int64_t at = active.is_null() ? 0 : active.as_int(-1);
    if (at >= 0 && at < static_cast<std::int64_t>(arguments.size())) {
        const json::Value& argument = arguments[static_cast<std::size_t>(at)];
        std::tie(out.from, out.to) = argument_in(out.label, argument["label"]);
        out.markdown = read_markdown(argument["documentation"]);
    }
    const std::string about = read_markdown(one["documentation"]);
    if (!about.empty()) out.markdown += (out.markdown.empty() ? "" : "\n\n") + about;
    return out;
}

std::vector<editor::Mark> read_marks(const json::Value& diagnostics, Places& places, const std::string& path) {
    std::vector<editor::Mark> out;
    for (const json::Value& entry : diagnostics.items()) {
        if (out.size() == kMostMarks) break;
        editor::Mark mark;
        mark.message = message_of(entry);
        if (mark.message.empty()) continue;
        mark.message = shortened(mark.message + related_places(entry, path), kLongestMessage);
        mark.range = places.read_range(entry["range"]);
        mark.level = level_of(entry["severity"]);
        mark.source = shortened(entry["source"].as_string(), 100);
        const json::Value& code = entry["code"];
        mark.code = code.is_number() ? std::to_string(code.as_int()) : shortened(code.as_string(), 100);
        out.push_back(std::move(mark));
    }
    return out;
}

Edits read_edits(const json::Value& edits, Places& places) {
    Edits all;
    for (const json::Value& entry : edits.items()) {
        if (entry["range"].is_object() && entry["newText"].is_string()) all.emplace_back(places.read_range(entry["range"]), entry["newText"].as_string());
    }
    std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first.start < b.first.start; });
    Edits out;
    for (auto& [range, words] : all) {
        if (!out.empty() && out.back().first.empty() && out.back().first.start == range.start) {
            // Two at one place: the first one's words come first.
            out.back().first = range;
            out.back().second += words;
            continue;
        }
        if (!out.empty() && range.start < out.back().first.end) return {};
        out.emplace_back(range, std::move(words));
    }
    return out;
}

std::vector<Place> read_places(const json::Value& result, Library& library, Units units) {
    std::vector<Place> out;
    const auto add = [&](const json::Value& entry) {
        const bool link = entry.has("targetUri");
        std::string path = path_of(entry[link ? "targetUri" : "uri"].as_string());
        if (path.empty() || out.size() == kMostPlaces) return;
        Places places(library.text(path), units);
        const text::Range range = places.read_range(entry[link ? "targetSelectionRange" : "range"]);
        const Place place{std::move(path), range};
        const auto same = [&place](const Place& other) { return other.path == place.path && other.range == place.range; };
        if (std::none_of(out.rbegin(), out.rbegin() + std::min<std::ptrdiff_t>(20, std::ssize(out)), same)) out.push_back(place);
    };
    if (result.is_array()) std::for_each(result.items().begin(), result.items().end(), add);
    else if (result.is_object()) add(result);
    return out;
}

std::optional<std::vector<FileEdit>> read_file_edits(const json::Value& result, Library& library, Units units) {
    const auto files = edits_by_file(result);
    if (!files) return std::nullopt;
    std::vector<FileEdit> out;
    for (const auto& [path, edits] : *files) {
        Places places(library.text(path), units);
        Edits read = read_edits(*edits, places);
        if (read.empty() && !edits->items().empty()) return std::nullopt; // not a part of it only
        if (!read.empty()) out.push_back({path, std::move(read)});
    }
    return out;
}

} // namespace guoi::lsp
