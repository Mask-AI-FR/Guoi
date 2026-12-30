// Finding and replacing in this text: what the bar at the top right and its
// shortcuts do.
#pragma once

#include "editor/document.hpp"
#include "text/matcher.hpp"

#include <cstddef>
#include <string>

namespace guoi::editor {

struct Pane;

struct FindBar {
    bool open = false;
    bool replaces = false;  // with a second line for what comes instead
    std::string with;
    std::string note;       // said in place of the count: "12 replaced"
    std::size_t start = 0;  // where the caret was; while words are typed, the first place after it is shown
    Cursor shown;           // what the bar has selected last: anything else was the user
};

// Selected words become the words to look for. Again while it is open: the
// keyboard goes back to it, with everything in the field selected.
void open_find(Pane& pane, bool replaces);
void close_find(Pane& pane); // the keyboard goes to the code
void show_replacing(Pane& pane, bool replaces);

// Other words or another way to compare: goes to the first place after the start.
void look_for(Pane& pane, text::SearchFor wanted);
void go_to_place(Pane& pane, bool back);
// The place the cursor is at, then on to the next. From anywhere else it only goes there first.
void replace_here(Pane& pane);
void replace_all(Pane& pane); // one undo step

// The keyboard goes to one of the two fields, with everything in it selected.
void write_in_bar(Pane& pane, bool replacing);
[[nodiscard]] std::string find_key(const Pane& pane); // of the two fields
[[nodiscard]] std::string replace_key(const Pane& pane);
[[nodiscard]] std::string with_commas(std::size_t number); // "12,345"

} // namespace guoi::editor
