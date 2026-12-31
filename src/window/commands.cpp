#include "window/commands.hpp"

#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/menus.hpp"
#include "window/view_actions.hpp"

#include <bamboo/core/window_extras.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace guoi::window {

namespace {

using keys::Focus;

class List {
public:
    explicit List(WindowState& state) : m_state(state) {}

    using Task = void (*)(WindowState&);
    using Test = bool (*)(WindowState&);
    // Five words, because each call is one row of a table.
    keys::Command& add(std::string_view id, std::string_view title, std::initializer_list<std::string_view> chords, Task task, Test enabled = nullptr) {
        keys::Command command;
        command.id = id;
        command.title = title;
        command.chords = keys::chords(chords);
        command.run = [&state = m_state, task] { task(state); };
        if (enabled) command.enabled = [&state = m_state, enabled] { return enabled(state); };
        m_out.push_back(std::move(command));
        return m_out.back();
    }
    void take(std::vector<keys::Command> more) { std::ranges::move(more, std::back_inserter(m_out)); }
    [[nodiscard]] std::vector<keys::Command> done() { return std::move(m_out); }

private:
    WindowState& m_state;
    std::vector<keys::Command> m_out;
};

OpenFiles& files(WindowState& state) { return state.workspace->files(); }
bool has_text(WindowState& state) { return files(state).current_text() != nullptr; }
bool has_tab(WindowState& state) { return files(state).tabs().current() != nullptr; }
bool has_path(WindowState& state) { return has_tab(state) && !files(state).tabs().current()->path.empty(); }
bool has_folder(WindowState& state) { return !state.workspace->root().empty(); }
bool has_branch(WindowState& state) { return has_folder(state) && state.workspace->parts().repositories->current(); }

void add_file_commands(List& list) {
    list.add("file.new", "New file", {"Ctrl+N"}, [](WindowState& state) { files(state).open_new(); });
    list.add("file.open", "Open a folder or a file", {"Ctrl+O"}, ask_what_to_open);
    list.add("file.before", "Open an earlier folder", {"Ctrl+Alt+O"}, choose_earlier_folder);
    // At the prompt of a terminal too, out of habit. A program that fills the
    // terminal, such as nano, has its own meaning for the key and keeps it.
    list.add("file.save", "Save", {"Ctrl+S"}, [](WindowState& state) { state.workspace->saver().save(*files(state).current_text()); }, has_text).focus = Focus::prompt;
    list.add("file.save_as", "Save as", {"Ctrl+Alt+S"}, [](WindowState& state) { state.workspace->saver().save_as(*files(state).current_text()); }, has_text);
    list.add("file.save_all", "Save all files", {"Ctrl+Shift+S"}, [](WindowState& state) { state.workspace->saver().save_all(files(state).texts()); });
    list.add("file.close", "Close this tab", {"Ctrl+W"}, [](WindowState& state) { state.workspace->closing().close({files(state).tabs().current()->id}); }, has_tab);
    list.add("file.close_others", "Close the other tabs", {}, [](WindowState& state) { close_other_tabs(state, files(state).tabs().current()->id); }, has_tab);
    list.add("file.reopen", "Open the last closed tab again", {"Ctrl+Shift+T"}, [](WindowState& state) { files(state).reopen(); });
    list.add("file.copy_path", "Copy the path of this file", {}, [](WindowState& state) { state.ui.set_clipboard_text(files(state).tabs().current()->path); }, has_path);
    list.add("file.language", "Choose the language of this file", {}, choose_language, has_text);
}

void add_go_commands(List& list) {
    list.add("tab.next", "Next tab", {"Ctrl+Tab", "Ctrl+PageDown"}, [](WindowState& state) { step_tab(state, 1); }, has_tab);
    list.add("tab.previous", "Previous tab", {"Ctrl+Shift+Tab", "Ctrl+PageUp"}, [](WindowState& state) { step_tab(state, -1); }, has_tab);
    // The title bar shows this key all the time, so it works at a prompt too.
    list.add("go.anything", "Find anything", {"Ctrl+K", "Ctrl+P"}, [](WindowState& state) { state.palette.open(); }).focus = Focus::prompt;
    list.add("go.command", "Find a command", {"Ctrl+Shift+P", "F1"}, [](WindowState& state) { state.palette.open(">"); });
    list.add("go.line", "Go to a line", {"Ctrl+G"}, [](WindowState& state) { state.palette.open(":"); }, has_text);
    list.add("go.function", "Go to a function", {"Ctrl+Shift+O"}, [](WindowState& state) { state.palette.open("@"); }, has_text);
    list.add("go.back", "Go back", {"Alt+Left"}, [](WindowState& state) { state.workspace->go_back(); });
    list.add("go.forward", "Go forward", {"Alt+Right"}, [](WindowState& state) { state.workspace->go_forward(); });
    // From a terminal too: this is the way out of it.
    list.add("go.code", "Go to the code", {"Ctrl+1"}, focus_page).focus = Focus::everywhere;
}

void add_view_commands(List& list) {
    list.add("view.files", "Show the files", {"Ctrl+Shift+E"}, [](WindowState& state) { show_side(state, SideView::files); }, has_folder);
    list.add("view.search", "Search in all files", {"Ctrl+Shift+F"}, search_everywhere, has_folder);
    list.add("view.replace", "Replace in all files", {"Ctrl+Shift+H"}, replace_everywhere, has_folder);
    list.add("view.changes", "Show the changes", {"Ctrl+Shift+G"}, show_changes, has_folder);
    list.add("view.problems", "Show the problems", {"Ctrl+Shift+M"}, [](WindowState& state) { state.workspace->show_side(SideView::problems); });
    list.add("view.side", "Show or hide the side bar", {"Ctrl+B"}, toggle_side, has_folder);
    keys::Command& panel = list.add("view.terminal", "Show or hide the terminal", {"Ctrl+J", "Ctrl+`"}, toggle_terminal);
    panel.focus = Focus::everywhere;
    // The key above Tab, whatever a keyboard prints on it: ` in the US, ² in France.
    panel.chords.push_back({.mods = keys::kCtrl, .key = '`'});
    list.add("terminal.new", "New terminal", {"Ctrl+Shift+J"}, new_terminal).focus = Focus::everywhere;
    list.add("view.branches", "Go to another branch", {}, show_branches, has_branch);
    list.add("view.bigger", "Bigger text", {"Ctrl++", "Ctrl+=", "Ctrl+Shift++", "Ctrl+Shift+="}, [](WindowState& state) { zoom(state, 1); });
    list.add("view.smaller", "Smaller text", {"Ctrl+-"}, [](WindowState& state) { zoom(state, -1); });
    list.add("view.normal", "Normal text size", {"Ctrl+0"}, [](WindowState& state) { zoom(state, 0); });
    list.add("view.wrap", "Wrap long lines", {"Alt+Z"}, [](WindowState& state) {
        TextFile& file = *files(state).current_text();
        file.set_wraps(!file.wraps());
    }, has_text);
    list.add("view.colours", "Switch between dark and light", {}, [](WindowState&) { switch_colours(); });
    list.add("view.theme", "Change the theme", {}, choose_theme);
}

void add_window_commands(List& list) {
    list.add("run.start", "Run", {"F5"}, [](WindowState& state) { state.runner.start(); }).focus = Focus::everywhere;
    list.add("run.stop", "Stop what runs", {"Shift+F5"}, [](WindowState& state) { state.runner.stop(); },
             [](WindowState& state) { return state.runner.running(); }).focus = Focus::everywhere;
    list.add("run.choose", "Choose what to run", {"Ctrl+F5"}, open_run_menu);
    list.add("settings.open", "Settings", {"Ctrl+,"}, open_settings);
    list.add("window.new", "New window", {"Ctrl+Shift+N"}, open_another_window);
    list.add("window.full", "Full screen", {"F11"}, [](WindowState& state) { bamboo::toggle_fullscreen(state.ui); });
    list.add("window.update", "Check for updates", {}, [](WindowState& state) {
        if (state.updater.state() == Updater::State::idle) state.updater.check(false);
        else state.updater.act();
    });
    list.add("window.about", "About Guoi", {}, [](WindowState&) { say_about(); });
    list.add("window.close", "Close the window", {"Ctrl+Q"}, [](WindowState& state) { state.ui.window_close(); });
}

// Always in the list, so that their keys can be changed; useful only while one
// sees the terminals.
std::vector<keys::Command> terminal_commands(WindowState& state) {
    std::vector<keys::Command> out = state.workspace->parts().terminals->commands();
    for (keys::Command& command : out) {
        command.enabled = [&state, own = std::move(command.enabled)] { return state.workspace->layout().terminal && (!own || own()); };
    }
    return out;
}

keys::Holder holder(WindowState& state) {
    const terminal::Terminals& terminals = *state.workspace->parts().terminals;
    if (terminals.focused()) return terminals.filled() ? keys::Holder::program : keys::Holder::terminal;
    TextFile* file = files(state).current_text();
    return file && file->view().focused() ? keys::Holder::code : keys::Holder::other;
}

// A key that is held down types letters and moves on; it does not open ten
// windows or start the program again.
bool may_repeat(std::string_view id) {
    constexpr std::array<std::string_view, 6> kSteps = {"tab.next", "tab.previous", "go.back", "go.forward", "view.bigger", "view.smaller"};
    return id.starts_with("editor.") || std::ranges::find(kSteps, id) != kSteps.end();
}

// Plain keys only type, so nobody looks through a list for each letter.
bool only_types(const bamboo::GlobalKeyEvent& event) {
    const bool plain = (event.mods & (keys::kCtrl | keys::kAlt | keys::kSuper)) == 0;
    return plain && (event.key < keys::kF1 || event.key > keys::kF12);
}

// The palette and the dialog for places have the keyboard for themselves.
bool works_now(WindowState& state, std::string_view id) {
    if (id == "window.close") return true;
    if (state.palette.is_open()) return id == "go.anything" || id == "go.command";
    return !state.place_dialog.is_open();
}

// The keys of the palette mean something else while it is open.
void carry_out(WindowState& state, const keys::Command& command) {
    if (state.palette.is_open() && command.id == "go.anything") return state.palette.close();
    if (state.palette.is_open() && command.id == "go.command") return state.palette.open(">");
    command.run();
}

} // namespace

std::vector<keys::Command> commands_with_usual_keys(WindowState& state, Page* page) {
    List list(state);
    add_file_commands(list);
    add_go_commands(list);
    add_view_commands(list);
    add_window_commands(list);
    if (state.workspace->parts().changes) list.take(state.workspace->parts().changes->commands());
    list.take(terminal_commands(state));
    if (page) list.take(page->commands());
    return list.done();
}

std::vector<keys::Command> commands_now(WindowState& state) {
    return settings::with_own_keys(commands_with_usual_keys(state, files(state).current_page()));
}

bamboo::KeyResult key_pressed(WindowState& state, const bamboo::GlobalKeyEvent& event) {
    if (only_types(event) || look::overlay_open()) return {};
    const std::vector<keys::Command> commands = commands_now(state);
    const keys::Command* command = keys::find(commands, event, holder(state));
    if (!command || !works_now(state, command->id)) return {};
    if (!event.repeat() || may_repeat(command->id)) carry_out(state, *command);
    // People type on without looking. What the command opened gets the keyboard
    // when it is drawn, and the letters typed until then belong in there.
    if (!event.repeat()) look::hold_typing();
    return {.handled = true, .suppress_text = true};
}

} // namespace guoi::window
