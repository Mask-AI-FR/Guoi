// Opening folders and files, and letting the window go.
#include "window/window_state.hpp"

#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/commands.hpp"
#include "window/menus.hpp"
#include "window/place_lines.hpp"
#include "window/view_actions.hpp"

#include <bamboo/core/window_extras.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iterator>
#include <system_error>
#include <utility>

namespace guoi::window {

namespace {

constexpr std::size_t kFoldersKept = 30;

Palette::Hooks palette_hooks(WindowState& state) {
    Palette::Hooks out;
    out.find = [&state](const std::string& typed, int most, std::function<void(Palette::Hooks::Found)> answer) {
        if (project::Index* index = state.workspace->parts().index.get()) index->find(typed, most, std::move(answer));
        else answer({});
    };
    out.lately = [&state] {
        std::vector<std::string> paths = state.workspace->lately();
        if (const Tab* tab = state.workspace->files().tabs().current()) std::erase(paths, tab->path);
        return paths;
    };
    out.root = [&state] { return state.workspace->root(); };
    out.commands = [&state] { return commands_now(state); };
    out.text = [&state] { return state.workspace->files().current_text(); };
    out.open = [&state](const lsp::Place& place) { state.workspace->go_to(place); };
    out.open_file = [&state](const std::string& path) { state.workspace->open(path); };
    out.search = [&state](const std::string& words) {
        if (!state.workspace->parts().search) return look::say("Open a folder first to search in all its files");
        state.workspace->show_side(SideView::search);
        state.workspace->parts().search->start(words);
    };
    return out;
}

void choose_a_place(WindowState& state, const std::string& title, const std::vector<lsp::Place>& places) {
    const auto open_text = [&state](const std::string& path) -> std::optional<text::Text> {
        TextFile* file = state.workspace->files().text_of(path);
        return file ? std::optional(file->text()) : std::nullopt;
    };
    name_places(places, open_text, state.lifetime.guard([&state, title](const std::vector<NamedPlace>& named) {
        state.palette.choose(title, place_rows(named, state.workspace->root(), [&state](const lsp::Place& place) { state.workspace->go_to(place); }));
    }));
}

void ask_where_to_save(WindowState& state, TextFile& file, std::function<void(const std::string&)> chosen) {
    PlaceDialog::Wish wish{.title = "Save as", .folder = {}, .name = {}, .chosen = std::move(chosen)};
    if (!file.path().empty()) {
        wish.folder = folder_above(file.path());
        wish.name = std::filesystem::path(file.path()).filename().string();
    } else {
        const std::vector<std::string>& endings = file.language().endings;
        wish.folder = state.workspace->root().empty() ? platform::home_folder().string() : state.workspace->root();
        wish.name = "new file" + (endings.empty() ? std::string(".txt") : endings.front());
    }
    state.place_dialog.open(std::move(wish));
}

Workspace::Hooks workspace_hooks(WindowState& state) {
    Workspace::Hooks out;
    out.choose = [&state](const std::string& title, const std::vector<lsp::Place>& places) { choose_a_place(state, title, places); };
    out.code_menu = [&state](float x, float y) { open_code_menu(state, x, y); };
    out.zoom = [&state](int steps) { zoom(state, steps); };
    out.choose_place = [&state](TextFile& file, std::function<void(const std::string&)> chosen) { ask_where_to_save(state, file, std::move(chosen)); };
    out.ran = [&state](int code) {
        if (state.updater.state() == Updater::State::in_terminal && !state.workspace->parts().terminals->running("Update")) {
            state.updater.terminal_ended(code);
            return;
        }
        state.runner.ended(code);
    };
    return out;
}

Updater::Hooks updater_hooks(WindowState& state) {
    Updater::Hooks out;
    out.changed = [] { platform::repaint(); };
    out.run_in_terminal = [&state](const std::string& command) {
        Workspace& workspace = *state.workspace;
        workspace.layout().terminal = true;
        workspace.parts().terminals->run("Update", command);
        workspace.parts().terminals->focus();
        platform::repaint();
    };
    out.restart = [&state] { restart_window(state); };
    return out;
}

void remember_folder(const std::string& folder) {
    std::vector<std::string>& folders = settings::remembered().folders;
    std::erase(folders, folder);
    folders.insert(folders.begin(), folder);
    if (folders.size() > kFoldersKept) folders.resize(kFoldersKept);
    settings::save_remembered();
}

// Saves nothing: every text is saved or given up when this runs.
void switch_to(WindowState& state, const std::string& folder) {
    state.workspace->remember();
    platform::in_background([folder] { return read_session(session_file(platform::state_folder(), folder)); },
                            state.lifetime.guard([&state, folder](Session session) { start_with(state, folder, std::move(session)); }));
}

// A program in a terminal may hold work too: an editor, a long calculation.
void ask_about_programs(WindowState& state, const std::function<void()>& then) {
    const std::vector<std::string> busy = state.workspace->parts().terminals->busy();
    if (busy.empty()) return then();
    look::Question question;
    question.title = busy.size() == 1 ? "Stop what runs in the terminal?" : "Stop what runs in the terminals?";
    question.body = listed(busy) + (busy.size() == 1 ? " is still working. It ends when you go on." : " are still working. They end when you go on.");
    question.answers = {{.words = "Stop and close", .main = true, .click = then}, {.words = "Cancel"}};
    look::ask(std::move(question));
}

// "Replace all" comes first: it changes open files too, and in the middle of it
// some files would have the new words and others the old ones.
void leave(WindowState& state, const std::function<void()>& then) {
    const auto go_on = [&state, then] { state.workspace->closing().leave([&state, then] { ask_about_programs(state, then); }); };
    const auto& search = state.workspace->parts().search; // only with a folder
    if (search) search->when_replaced(state.lifetime.guard(go_on));
    else go_on();
}

// The end came right behind a save: the words are safe, only their copy was still
// there. Asking for them would say that something is missing.
bool is_on_disk(const Note& note) {
    int lost = 0;
    const std::string bytes = text::to_bytes(note.text, note.format, &lost);
    const platform::Result<std::string> there = platform::read_file(note.path);
    return lost == 0 && there && *there == bytes;
}

struct LeftBehind {
    std::vector<Note> notes;
    std::vector<std::unique_ptr<NoteFolder>> folders;
};
LeftBehind find_left_behind() {
    LeftBehind out;
    for (auto& folder : NoteFolder::left_behind(platform::state_folder() / "unsaved")) {
        std::vector<Note> notes = folder->read();
        std::erase_if(notes, is_on_disk);
        if (notes.empty()) {
            folder->remove_read();
            continue;
        }
        std::ranges::move(notes, std::back_inserter(out.notes));
        out.folders.push_back(std::move(folder));
    }
    return out;
}

} // namespace

WindowState::WindowState(bamboo::Ui& ui_)
    : ui(ui_), palette(palette_hooks(*this)), runner([this]() -> Workspace& { return *workspace; }), updater(updater_hooks(*this)) {
    follow_settings(*this);
}

void start_with(WindowState& state, const std::string& folder, Session session) {
    state.workspace.reset(); // its servers and terminals end before new ones start
    state.workspace = std::make_unique<Workspace>(folder, platform::home_folder().string(), workspace_hooks(state));
    if (folder.empty()) return platform::repaint();
    remember_folder(folder);
    state.workspace->restore(std::move(session));
    platform::repaint();
}

void open_folder(WindowState& state, const std::string& folder) {
    if (folder == state.workspace->root()) return;
    leave(state, [&state, folder] { switch_to(state, folder); });
}

void open_path(WindowState& state, const std::string& path) {
    enum class What { nothing, folder, file };
    const auto look = [path] {
        std::error_code error;
        if (std::filesystem::is_directory(path, error)) return What::folder;
        return std::filesystem::exists(path, error) ? What::file : What::nothing;
    };
    platform::in_background(look, state.lifetime.guard([&state, path](What what) {
        if (what == What::folder) return open_folder(state, path);
        if (what == What::file) return state.workspace->open(path);
        look::say("There is no " + platform::shown(path) + " any more", true);
        std::erase(settings::remembered().folders, path);
        settings::save_remembered();
    }));
}

void open_dragged(WindowState& state, const std::string& path) {
    const auto is_file = [path] {
        std::error_code error;
        return std::filesystem::is_regular_file(path, error);
    };
    // A folder of the tree is open already. Opening it alone would close the
    // project around it, and nobody expects that from a slip of the hand.
    platform::in_background(is_file, state.lifetime.guard([&state, path](bool file) {
        if (file) state.workspace->open(path);
    }));
}

void ask_what_to_open(WindowState& state) {
    PlaceDialog::Wish wish{.title = "Open a folder or a file", .folder = {}, .name = {}, .chosen = [&state](const std::string& path) { open_path(state, path); }};
    // The next project most often lies beside this one.
    const std::vector<std::string>& before = settings::remembered().folders;
    const std::string near = !state.workspace->root().empty() ? state.workspace->root() : before.empty() ? std::string() : before.front();
    wish.folder = near.empty() ? platform::home_folder().string() : folder_above(near);
    state.place_dialog.open(std::move(wish));
}

void open_another_window(WindowState& state) {
    const auto start = [] {
        std::error_code error;
        const std::string program = std::filesystem::read_symlink("/proc/self/exe", error).string();
        return !error && platform::start_alone({{program, "--new"}});
    };
    platform::in_background(start, state.lifetime.guard([](bool started) {
        if (!started) look::say("Could not open another window", true);
    }));
}

// A big window goes back to the size it had before, also the next time. Full
// screen is for a moment and says nothing about the next time.
void remember_size(bamboo::Ui& ui) {
    if (bamboo::is_fullscreen(ui)) return;
    settings::Remembered& size = settings::remembered();
    size.maximized = ui.window_is_maximized();
    if (size.maximized) return;
    // On a sharp screen these are no whole numbers. Cut off instead of rounded,
    // the window would get a little smaller each time.
    size.width = static_cast<int>(std::lround(ui.width()));
    size.height = static_cast<int>(std::lround(ui.height()));
}

void restart_window(WindowState& state) {
    leave(state, [&state] {
        state.workspace->remember();
        remember_size(state.ui);
        settings::save_remembered();
        settings::finish();
        const std::string program = state.updater.executable().string();
        const std::string folder = state.workspace->root();
        const platform::Command cmd = folder.empty() ? platform::Command{{program, "--new"}} : platform::Command{{program, folder}};
        if (!program.empty() && platform::start_alone(cmd)) {
            state.may_go = true;
            state.ui.window_close();
        } else {
            look::say("Could not restart Guoi. Close and reopen it to use the new version.", true);
        }
    });
}

bool may_close(WindowState& state) {
    if (!state.may_go) {
        // The answer may come at once, while this still runs: then `true` below
        // closes the window. Later it has to be closed again.
        const auto waiting = std::make_shared<bool>(false);
        leave(state, [&state, waiting] {
            state.may_go = true;
            if (*waiting) state.ui.window_close();
        });
        *waiting = true;
    }
    // Good for one time: should the window stay after all, the next words count.
    if (!std::exchange(state.may_go, false)) return false;
    state.workspace->remember();
    remember_size(state.ui);
    settings::save_remembered();
    return true;
}

void offer_unsaved_texts(WindowState& state) {
    platform::in_background(find_left_behind, state.lifetime.guard([&state](LeftBehind found) {
        if (found.notes.empty()) return;
        std::vector<std::string> names;
        for (const Note& note : found.notes) names.push_back(note.path.empty() ? note.title : std::filesystem::path(note.path).filename().string());
        const auto left = std::make_shared<LeftBehind>(std::move(found));
        look::Question question;
        question.title = names.size() == 1 ? "Bring back one text?" : "Bring back " + std::to_string(names.size()) + " texts?";
        question.body = "Guoi ended before " + listed(names) + (names.size() == 1 ? " was saved." : " were saved.") + " The words are still here.";
        const auto bring = [&state, left] { state.workspace->bring_back(std::move(left->notes), std::move(left->folders)); };
        const auto forget = [left] {
            platform::in_background([left] {
                for (const auto& folder : left->folders) folder->remove_read();
            });
        };
        // Escape keeps them for the next time.
        question.answers = {{.words = "Bring back", .main = true, .click = bring}, {.words = "Throw away", .click = forget, .risky = true}};
        look::ask(std::move(question));
    }));
}

} // namespace guoi::window
