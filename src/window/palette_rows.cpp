#include "window/palette_rows.hpp"

#include "complete/completer.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <optional>

namespace guoi::window {

namespace {

std::string_view trimmed(std::string_view words) {
    const std::size_t first = words.find_first_not_of(" \t");
    if (first == std::string_view::npos) return {};
    return words.substr(first, words.find_last_not_of(" \t") - first + 1);
}

constexpr std::size_t kCommandsBesideFiles = 3;

using Marks = std::vector<std::pair<std::size_t, std::size_t>>;

// Single bytes to runs of them: {0, 1, 4} is {0-2, 4-5}.
Marks runs(const std::vector<int>& places, std::size_t skip = 0) {
    Marks out;
    for (const int place : places) {
        const auto at = static_cast<std::size_t>(place);
        if (at < skip) continue;
        if (!out.empty() && out.back().second == at - skip) ++out.back().second;
        else out.push_back({at - skip, at - skip + 1});
    }
    return out;
}

// Rows with points, best first; equal ones stay in the order they came.
struct Ranked {
    PaletteRow row;
    int points = 0;
};
std::vector<PaletteRow> best_first(std::vector<Ranked> all, std::size_t most) {
    std::ranges::stable_sort(all, std::greater<>(), &Ranked::points);
    std::vector<PaletteRow> out;
    for (std::size_t i = 0; i < std::min(most, all.size()); ++i) out.push_back(std::move(all[i].row));
    return out;
}

std::string_view icon_of(syntax::SymbolKind kind) {
    switch (kind) {
    case syntax::SymbolKind::function:
    case syntax::SymbolKind::method: return "Code";
    case syntax::SymbolKind::type: return "Component";
    case syntax::SymbolKind::constant: return "Tag";
    case syntax::SymbolKind::variable: return "Box";
    case syntax::SymbolKind::module: return "Layers";
    case syntax::SymbolKind::heading: return "Hash";
    case syntax::SymbolKind::other: break;
    }
    return "Symbols";
}

std::string folder_of(const std::string& path, const std::string& root) {
    const std::filesystem::path folder = std::filesystem::path(path).parent_path();
    if (root.empty() || !path.starts_with(root)) return platform::shown(folder);
    const std::string inside = folder.lexically_relative(root).string();
    return inside == "." ? std::string() : inside;
}

bool can_choose(const keys::Command& command) {
    // These two only open the list that is open already.
    if (command.id == "go.anything" || command.id == "go.command") return false;
    return !command.enabled || command.enabled();
}

PaletteRow row_of(const keys::Command& command, Marks marks) {
    PaletteRow row;
    row.words = command.title;
    row.icon = "ChevronRight"; // like the sign that leads to them
    if (!command.chords.empty()) row.note = keys::shown(command.chords.front());
    row.marks = std::move(marks);
    row.run = command.run;
    return row;
}

bool same_letter(char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); }

// Where each typed word begins a word of `title`: "new te" fits "New terminal".
// Nothing when one of them does not.
std::optional<Marks> words_that_begin_with(std::string_view typed, std::string_view title) {
    Marks out;
    std::size_t from = 0;
    for (typed = trimmed(typed); !typed.empty();) {
        const std::string_view word = typed.substr(0, typed.find(' '));
        const auto begins = [&](std::size_t at) {
            return (at == 0 || title[at - 1] == ' ') && std::ranges::equal(word, title.substr(at, word.size()), same_letter);
        };
        while (from < title.size() && !begins(from)) ++from;
        if (from == title.size()) return std::nullopt;
        out.push_back({from, from + word.size()});
        from += word.size();
        typed = trimmed(typed.substr(word.size()));
    }
    return out;
}

std::optional<int> number(std::string_view& words) {
    int out = 0;
    const auto [end, error] = std::from_chars(words.data(), words.data() + words.size(), out);
    if (error != std::errc{}) return std::nullopt;
    words.remove_prefix(static_cast<std::size_t>(end - words.data()));
    return out;
}

} // namespace

Typed read_typed(std::string_view typed) {
    const std::string_view words = trimmed(typed);
    if (words.empty()) return {};
    const auto rest = [&words] { return std::string(trimmed(words.substr(1))); };
    switch (words.front()) {
    case '>': return {Looking::commands, rest()};
    case '@': return {Looking::functions, rest()};
    case ':': return {Looking::line, rest()};
    default: return {Looking::anything, std::string(words)};
    }
}

std::vector<PaletteRow> command_rows(const std::string& words, const std::vector<keys::Command>& commands, std::size_t most) {
    std::vector<Ranked> all;
    for (const keys::Command& command : commands) {
        if (!can_choose(command)) continue;
        std::vector<int> places;
        const int points = complete::fit(words, command.title, &places);
        if (points > 0) all.push_back({row_of(command, runs(places)), points});
    }
    return best_first(std::move(all), most);
}

std::vector<PaletteRow> commands_beside_files(const std::string& words, const std::vector<keys::Command>& commands) {
    std::vector<PaletteRow> out;
    for (const keys::Command& command : commands) {
        if (out.size() == kCommandsBesideFiles) break;
        if (!can_choose(command)) continue;
        std::optional<Marks> marks = words_that_begin_with(words, command.title);
        if (marks) out.push_back(row_of(command, std::move(*marks)));
    }
    return out;
}

std::vector<PaletteRow> function_rows(const std::string& words, const std::vector<syntax::Symbol>& symbols,
                                      const std::function<void(text::Range)>& go) {
    std::vector<Ranked> all;
    for (const syntax::Symbol& symbol : symbols) {
        std::vector<int> places;
        const int points = complete::fit(words, symbol.name, &places);
        if (points == 0) continue;
        PaletteRow row;
        row.words = symbol.name;
        row.icon = icon_of(symbol.kind);
        row.note = std::to_string(symbol.first_line + 1);
        row.marks = runs(places);
        row.depth = words.empty() ? symbol.depth : 0;
        row.run = [go, range = symbol.name_range] { go(range); };
        all.push_back({std::move(row), words.empty() ? 0 : points});
    }
    return best_first(std::move(all), all.size());
}

PaletteRow found_row(const project::Index::Found& found, const OpenFile& open) {
    PaletteRow row;
    const std::size_t slash = found.shown.rfind('/');
    const std::size_t name = slash == std::string::npos ? 0 : slash + 1;
    row.words = found.shown.substr(name);
    row.file = row.words;
    row.place = name == 0 ? std::string() : found.shown.substr(0, name - 1);
    row.marks = runs(found.places, name);
    row.run = [open, path = found.path] { open(path); };
    return row;
}

std::vector<PaletteRow> lately_rows(const std::vector<std::string>& paths, const std::string& root, std::size_t most, const OpenFile& open) {
    std::vector<PaletteRow> out;
    for (const std::string& path : paths) {
        if (out.size() == most) break;
        PaletteRow row;
        row.words = std::filesystem::path(path).filename().string();
        row.file = row.words;
        row.place = folder_of(path, root);
        row.run = [open, path] { open(path); };
        out.push_back(std::move(row));
    }
    return out;
}

std::vector<PaletteRow> line_rows(const std::string& words, int lines, const std::function<void(text::Range)>& go) {
    std::string_view rest = words;
    const std::optional<int> line = number(rest);
    if (!line) return {};
    std::optional<int> column;
    if (rest.starts_with(':') || rest.starts_with(',')) {
        rest.remove_prefix(1);
        column = number(rest);
    }
    const int shown_line = std::clamp(*line, 1, std::max(1, lines));
    const text::Position at{shown_line - 1, column ? std::max(0, *column - 1) : 0};
    PaletteRow row;
    row.words = "Go to line " + std::to_string(shown_line);
    if (column) row.words += ", column " + std::to_string(at.column + 1);
    if (shown_line != *line) row.place = "the last one";
    row.icon = "ArrowRight";
    row.run = [go, at] { go({at, at}); };
    return {row};
}

std::vector<PaletteRow> place_rows(const std::vector<NamedPlace>& places, const std::string& root,
                                   const std::function<void(const lsp::Place&)>& open) {
    std::vector<PaletteRow> out;
    for (const NamedPlace& one : places) {
        const std::string name = std::filesystem::path(one.place.path).filename().string();
        const std::string line(trimmed(one.line));
        PaletteRow row;
        row.file = name;
        row.words = line.empty() ? name : line;
        row.place = line.empty() ? folder_of(one.place.path, root) : std::string();
        row.note = (line.empty() ? "line " : name + ":") + std::to_string(one.place.range.start.line + 1);
        row.run = [open, place = one.place] { open(place); };
        out.push_back(std::move(row));
    }
    return out;
}

std::vector<PaletteRow> fitting_rows(const std::string& words, const std::vector<PaletteRow>& rows) {
    std::vector<PaletteRow> out;
    for (const PaletteRow& row : rows) {
        std::vector<int> places;
        const bool named = complete::fit(words, row.words, &places) > 0;
        if (!named && complete::fit(words, row.place) == 0 && complete::fit(words, row.note) == 0) continue;
        out.push_back(row);
        out.back().marks = named ? runs(places) : Marks();
    }
    return out;
}

} // namespace guoi::window
