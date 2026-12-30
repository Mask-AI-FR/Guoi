#include "editor/commands.hpp"

#include "editor/clipboard.hpp"
#include "editor/cursor_commands.hpp"
#include "editor/find_commands.hpp"
#include "editor/fold_commands.hpp"
#include "editor/line_commands.hpp"
#include "editor/typing.hpp"

#include <initializer_list>
#include <string_view>

namespace guoi::editor {

namespace {

// One line per command keeps the whole list readable at a glance.
class List {
public:
    explicit List(Pane& pane) : m_pane(pane) {}

    template <class Task>
    void add(std::string_view id, std::string_view title, std::initializer_list<std::string_view> chords, Task task) {
        m_out.push_back({"editor." + std::string(id), std::string(title), keys::chords(chords), m_pane.callback(task), {}, m_focus});
    }
    // Where the keyboard has to be for those that come next.
    void with_keyboard_in(keys::Focus focus) { m_focus = focus; }
    std::vector<keys::Command> done() { return std::move(m_out); }

private:
    Pane& m_pane;
    keys::Focus m_focus = keys::Focus::code;
    std::vector<keys::Command> m_out;
};

void go_through_history(Pane& pane, bool back) {
    pane.act([&] {
        pane.run.stop();
        back ? pane.document.undo() : pane.document.redo();
        if (pane.snippet.collapsed()) pane.snippet.stop();
    });
}

void select_all(Pane& pane) {
    pane.act([&] { pane.document.set_cursors({{0, pane.text().size()}}); });
    // Nobody who selects everything wants to be taken to the end of the file.
    pane.screen.scroll_y_to(pane.screen.scroll_y());
}

void add_writing(List& list) {
    list.add("undo", "Undo", {"Ctrl+Z"}, [](Pane& pane) { go_through_history(pane, true); });
    list.add("redo", "Redo", {"Ctrl+Shift+Z", "Ctrl+Y"}, [](Pane& pane) { go_through_history(pane, false); });
    list.add("cut", "Cut", {"Ctrl+X"}, [](Pane& pane) { cut(pane); });
    list.add("copy", "Copy", {"Ctrl+C"}, [](Pane& pane) { copy(pane); });
    list.add("paste", "Paste", {"Ctrl+V"}, [](Pane& pane) { paste(pane); });
    list.add("select_all", "Select everything", {"Ctrl+A"}, [](Pane& pane) { select_all(pane); });
    list.add("upper", "Turn into capital letters", {}, [](Pane& pane) { change_case(pane, true); });
    list.add("lower", "Turn into small letters", {}, [](Pane& pane) { change_case(pane, false); });
}

void add_lines(List& list) {
    list.add("comment", "Comment lines", {"Ctrl+/", "Ctrl+:"}, [](Pane& pane) { comment_lines(pane); });
    list.add("indent", "Move lines to the right", {}, [](Pane& pane) { indent_lines(pane); });
    list.add("outdent", "Move lines to the left", {}, [](Pane& pane) { outdent_lines(pane); });
    list.add("move_up", "Move lines up", {"Alt+Up"}, [](Pane& pane) { move_lines(pane, true); });
    list.add("move_down", "Move lines down", {"Alt+Down"}, [](Pane& pane) { move_lines(pane, false); });
    list.add("copy_up", "Copy lines up", {"Shift+Alt+Up"}, [](Pane& pane) { copy_lines(pane, true); });
    list.add("copy_down", "Copy lines down", {"Shift+Alt+Down"}, [](Pane& pane) { copy_lines(pane, false); });
    list.add("delete_line", "Delete lines", {"Ctrl+Shift+K"}, [](Pane& pane) { delete_lines(pane); });
    list.add("join_lines", "Join lines", {}, [](Pane& pane) { join_lines(pane); });
    list.add("line_below", "New line below", {"Ctrl+Enter"}, [](Pane& pane) { new_line(pane, false); });
    list.add("line_above", "New line above", {"Ctrl+Shift+Enter"}, [](Pane& pane) { new_line(pane, true); });
    list.add("select_line", "Select the line", {"Ctrl+L"}, [](Pane& pane) { select_lines(pane); });
    list.add("sort_lines", "Sort lines", {}, [](Pane& pane) { sort_lines(pane); });
}

void add_cursors(List& list) {
    list.add("next_match", "Select the next same word", {"Ctrl+D"}, [](Pane& pane) { add_next_match(pane); });
    list.add("all_matches", "Select all same words", {"Ctrl+Shift+L"}, [](Pane& pane) { select_all_matches(pane); });
    list.add("cursor_up", "Add a cursor above", {"Ctrl+Alt+Up"}, [](Pane& pane) { add_cursor(pane, true); });
    list.add("cursor_down", "Add a cursor below", {"Ctrl+Alt+Down"}, [](Pane& pane) { add_cursor(pane, false); });
    list.add("grow", "Select more around it", {"Shift+Alt+Right"}, [](Pane& pane) { grow_selection(pane); });
    list.add("shrink", "Select less again", {"Shift+Alt+Left"}, [](Pane& pane) { shrink_selection(pane); });
    list.add("bracket", "Go to the other bracket", {"Ctrl+M"}, [](Pane& pane) { go_to_bracket(pane); });
}

void add_finding(List& list) {
    // Also from the bar itself, and from the side bar: there is one text to look in.
    list.with_keyboard_in(keys::Focus::any);
    list.add("find", "Find in this file", {"Ctrl+F"}, [](Pane& pane) { open_find(pane, false); });
    list.add("replace", "Replace in this file", {"Ctrl+H"}, [](Pane& pane) { open_find(pane, true); });
    list.add("find_next", "Go to the next place found", {"F3"}, [](Pane& pane) { go_to_place(pane, false); });
    list.add("find_previous", "Go to the place found before", {"Shift+F3"}, [](Pane& pane) { go_to_place(pane, true); });
    list.with_keyboard_in(keys::Focus::code);
}

void add_folding(List& list) {
    list.add("fold", "Fold this part", {"Ctrl+Alt+Left"}, [](Pane& pane) { fold_here(pane); });
    list.add("unfold", "Unfold this part", {"Ctrl+Alt+Right"}, [](Pane& pane) { unfold_here(pane); });
    list.add("fold_all", "Fold everything", {}, [](Pane& pane) { fold_all(pane); });
    list.add("unfold_all", "Unfold everything", {}, [](Pane& pane) { unfold_all(pane); });
}

} // namespace

std::vector<keys::Command> commands_of(Pane& pane) {
    List list(pane);
    add_writing(list);
    add_lines(list);
    add_cursors(list);
    add_finding(list);
    add_folding(list);
    return list.done();
}

} // namespace guoi::editor
