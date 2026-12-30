// A few commands with their usual keys, for the settings page of the tests.
#pragma once

#include "keys/keys.hpp"

#include <vector>

namespace guoi::test {

inline std::vector<keys::Command> sample_commands() {
    using keys::chords;
    return {{.id = "file.save", .title = "Save", .chords = chords({"Ctrl+S"})},
            {.id = "file.save_all", .title = "Save all", .chords = chords({"Ctrl+Alt+S"})},
            {.id = "go.file", .title = "Go to a file", .chords = chords({"Ctrl+P"})},
            {.id = "go.command", .title = "Find a command", .chords = chords({"Ctrl+Shift+P", "F1"})},
            {.id = "go.definition", .title = "Go to where it is made", .chords = chords({"F12"})},
            {.id = "editor.comment", .title = "Comment lines", .chords = chords({"Ctrl+/", "Ctrl+Shift+C"})},
            {.id = "editor.redo", .title = "Redo", .chords = chords({"Ctrl+Y", "Ctrl+Shift+Z"})},
            {.id = "editor.delete_line", .title = "Delete the line", .chords = chords({"Ctrl+Shift+K"})},
            {.id = "window.new", .title = "New window", .chords = chords({"Ctrl+Shift+N"})},
            {.id = "editor.sort", .title = "Sort lines", .chords = {}}};
}

} // namespace guoi::test
