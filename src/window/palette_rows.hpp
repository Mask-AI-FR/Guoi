// What the "find anything" list shows for what was typed. No drawing here.
#pragma once

#include "keys/keys.hpp"
#include "lsp/servers.hpp"
#include "project/index.hpp"
#include "syntax/syntax.hpp"
#include "text/text.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::window {

struct PaletteRow {
    std::string words;
    std::string icon;  // a line icon, or
    std::string file;  // the drawing of this file's type
    std::string place; // weak, after the words: the folder of a file
    std::string note;  // at the right end: a shortcut, a line
    std::vector<std::pair<std::size_t, std::size_t>> marks; // parts of `words` that were typed
    int depth = 0;     // of a function inside a class
    std::function<void()> run;
    std::function<void()> look; // runs while this row is highlighted, for a live preview
};

// The first sign says what is looked for: ">save", "@total", ":12".
enum class Looking { anything, commands, functions, line };
struct Typed {
    Looking looking = Looking::anything;
    std::string words; // without the sign and the spaces around
};
[[nodiscard]] Typed read_typed(std::string_view typed);

[[nodiscard]] std::vector<PaletteRow> command_rows(const std::string& words, const std::vector<keys::Command>& commands, std::size_t most);
// The few that stand below the files that were found: only those with a word
// that begins like the typed one. A looser fit would be noise there.
[[nodiscard]] std::vector<PaletteRow> commands_beside_files(const std::string& words, const std::vector<keys::Command>& commands);

// Outer ones first, as in the file, until something is typed.
[[nodiscard]] std::vector<PaletteRow> function_rows(const std::string& words, const std::vector<syntax::Symbol>& symbols,
                                                    const std::function<void(text::Range)>& go);

using OpenFile = std::function<void(const std::string& path)>;
[[nodiscard]] PaletteRow found_row(const project::Index::Found& found, const OpenFile& open);
// Files that were on screen before.
[[nodiscard]] std::vector<PaletteRow> lately_rows(const std::vector<std::string>& paths, const std::string& root, std::size_t most, const OpenFile& open);

// "12" or "12:4", counted from 1 and kept inside the text.
[[nodiscard]] std::vector<PaletteRow> line_rows(const std::string& words, int lines, const std::function<void(text::Range)>& go);

// One place in the code and the text that stands there.
struct NamedPlace {
    lsp::Place place;
    std::string line;
};
[[nodiscard]] std::vector<PaletteRow> place_rows(const std::vector<NamedPlace>& places, const std::string& root,
                                                 const std::function<void(const lsp::Place&)>& open);

// Those of a given list that fit what was typed, in their own order: by their
// words, or by what stands beside them.
[[nodiscard]] std::vector<PaletteRow> fitting_rows(const std::string& words, const std::vector<PaletteRow>& rows);

} // namespace guoi::window
