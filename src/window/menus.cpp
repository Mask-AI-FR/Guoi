#include "window/menus.hpp"

#include "git/branch_menu.hpp"
#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "settings/settings.hpp"
#include "syntax/language.hpp"
#include "window/commands.hpp"
#include "window/title_bar.hpp"
#include "window/view_actions.hpp"

#include <algorithm>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::window {

namespace {

constexpr std::size_t kFoldersInMenu = 8;

struct Wanted {
    std::string_view id; // empty: a line between two groups
    std::string_view icon;
};

// The commands with these ids as they are now. One that is not there or cannot
// run now is left out: a grey line in a menu only asks to be read.
std::vector<look::MenuItem> items_of(const std::vector<keys::Command>& commands, std::initializer_list<Wanted> wanted) {
    std::vector<look::MenuItem> out;
    for (const Wanted& one : wanted) {
        if (one.id.empty()) {
            if (!out.empty() && !out.back().words.empty()) out.push_back({});
            continue;
        }
        const auto command = std::ranges::find(commands, one.id, &keys::Command::id);
        if (command == commands.end() || (command->enabled && !command->enabled())) continue;
        look::MenuItem item{.words = command->title, .icon = std::string(one.icon), .run = command->run};
        if (!command->chords.empty()) item.shortcut = keys::shown(command->chords.front());
        out.push_back(std::move(item));
    }
    if (!out.empty() && out.back().words.empty()) out.pop_back();
    return out;
}

std::vector<std::string> earlier_folders(const WindowState& state) {
    std::vector<std::string> out = settings::remembered().folders;
    std::erase(out, state.workspace->root());
    return out;
}

} // namespace

void open_folder_menu(WindowState& state, float x, float y) {
    const std::vector<keys::Command> commands = commands_now(state);
    std::vector<look::MenuItem> items = items_of(commands, {{"file.open", "FolderOpen"}, {"file.new", "FileAdd"}, {"window.new", "WindowAdd"}});
    const std::vector<std::string> folders = earlier_folders(state);
    if (!folders.empty()) items.push_back({});
    for (std::size_t i = 0; i < std::min(kFoldersInMenu, folders.size()); ++i) {
        const std::string name = std::filesystem::path(folders[i]).filename().string();
        items.push_back({.words = name, .icon = "Folder", .run = [&state, folder = folders[i]] { open_folder(state, folder); }});
    }
    items.push_back({});
    for (look::MenuItem& item : items_of(commands, {{"settings.open", "Settings"}, {"go.command", "Keyboard"}})) {
        items.push_back(std::move(item));
    }
    const Updater::State update_state = state.updater.state();
    if (update_state == Updater::State::available || update_state == Updater::State::ready) {
        items.push_back({.words = state.updater.button_words(),
                         .icon = update_state == Updater::State::ready ? "ArrowClockwise" : "ArrowDownload",
                         .run = [&state] { state.updater.act(); }});
    }
    for (look::MenuItem& item : items_of(commands, {{"window.about", "Info"}})) items.push_back(std::move(item));
    look::open_menu(x, y, std::move(items));
}

void open_code_menu(WindowState& state, float x, float y) {
    look::open_menu(x, y, items_of(commands_now(state), {{"editor.cut", "Cut"},
                                                         {"editor.copy", "Copy"},
                                                         {"editor.paste", "ClipboardPaste"},
                                                         {},
                                                         {"help.definition", "ArrowRight"},
                                                         {"help.uses", "Search"},
                                                         {"help.explain", "Info"},
                                                         {"help.rename", "Pencil"},
                                                         {},
                                                         {"editor.comment", "Comment"},
                                                         {"help.format", "Broom"}}));
}

void open_tab_menu(WindowState& state, int tab, float x, float y) {
    const Tab* what = state.workspace->files().tabs().find(tab);
    if (!what) return;
    Workspace& workspace = *state.workspace;
    std::vector<look::MenuItem> items;
    items.push_back({.words = "Close", .shortcut = state.keys.of("file.close"), .icon = "Cancel", .run = [&workspace, tab] { workspace.closing().close({tab}); }});
    if (workspace.files().tabs().all().size() > 1) {
        items.push_back({.words = "Close the others", .run = [&state, tab] { close_other_tabs(state, tab); }});
    }
    if (what->guest) items.push_back({.words = "Keep it open", .icon = "Pin", .run = [&workspace, tab] { workspace.keep(tab); }});
    if (!what->path.empty()) {
        items.push_back({});
        items.push_back({.words = "Copy the path", .icon = "Copy", .run = [&state, path = what->path] { state.ui.set_clipboard_text(path); }});
        if (workspace.parts().files && what->path.starts_with(workspace.root() + "/")) {
            items.push_back({.words = "Show in the files", .icon = "Folder", .run = [&workspace, path = what->path] {
                workspace.show_side(SideView::files);
                workspace.parts().files->show(path);
            }});
        }
    }
    look::open_menu(x, y, std::move(items));
}

void open_run_menu(WindowState& state) {
    state.runner.open_menu(run_button_end(state.ui, bamboo::window_abilities(state.ui)), look::kTitleBar - 5);
}

void show_branches(WindowState& state) {
    const auto repository = state.workspace->parts().repositories->current();
    if (!repository) return;
    const git::Repositories& all = *state.workspace->parts().repositories;
    git::BranchHooks hooks;
    if (all.all().size() > 1) hooks.project = repository->name();
    hooks.show_changes = [&state] { show_changes(state); };
    hooks.choose = [&state](const std::string& title, const std::vector<look::MenuItem>& branches) {
        std::vector<PaletteRow> rows;
        for (const look::MenuItem& branch : branches) {
            PaletteRow row;
            row.words = branch.words;
            row.icon = "BranchFork2";
            row.note = branch.shortcut;
            row.run = branch.run;
            rows.push_back(std::move(row));
        }
        state.palette.choose(title, std::move(rows));
    };
    git::open_branch_menu(repository, 8, state.ui.height() - look::kStatusBar, std::move(hooks));
}

// ── Lists in the palette ───────────────────────────────────────────────────

void choose_language(WindowState& state) {
    TextFile* file = state.workspace->files().current_text();
    if (!file) return;
    std::vector<PaletteRow> rows;
    for (const syntax::Language& language : syntax::languages()) {
        PaletteRow row;
        row.words = language.name;
        row.file = !language.file_names.empty() ? language.file_names.front() : "a" + (language.endings.empty() ? ".txt" : language.endings.front());
        if (&language == &file->language()) row.note = "now";
        row.run = [file = file->weak_from_this(), &language] {
            const auto open = file.lock();
            if (!open) return;
            open->set_language(language);
            open->focus();
        };
        rows.push_back(std::move(row));
    }
    state.palette.choose("The language of this file", std::move(rows));
}

void choose_earlier_folder(WindowState& state) {
    std::vector<PaletteRow> rows;
    for (const std::string& folder : earlier_folders(state)) {
        const std::filesystem::path path = folder;
        PaletteRow row;
        row.words = path.filename().string();
        row.icon = "Folder";
        row.place = platform::shown(path.parent_path());
        row.run = [&state, folder] { open_folder(state, folder); };
        rows.push_back(std::move(row));
    }
    state.palette.choose("Open an earlier folder", std::move(rows));
}

void say_about() {
    look::Question question;
    question.title = "Guoi " GUOI_VERSION;
    question.body = "A light code editor for Linux. The window is made with bamboui, the colours of the code with tree-sitter, "
                    "the drawings with Material Icon Theme and ProIcons.";
    question.answers = {{.words = "OK", .main = true}};
    look::ask(std::move(question));
}

} // namespace guoi::window
