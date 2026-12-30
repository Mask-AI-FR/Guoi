#include "window/folder_parts.hpp"

#include "platform/tasks.hpp"

#include <algorithm>

namespace guoi::window {

namespace {

std::optional<project::FilesView::Badge> badge_of(const git::Repositories& repositories, const std::string& path) {
    const git::FileChange* change = repositories.change_of(path);
    if (!change) return std::nullopt;
    return project::FilesView::Badge{change->added, change->removed, change->what == git::What::added};
}

// "prices.py:12" in the output of a program: lines and columns begin at 1 there,
// and 0 means that none was written.
std::function<void(const std::string&, int, int)> open_place(const FolderHooks& hooks) {
    return [go_to = hooks.go_to, open = hooks.open](const std::string& path, int line, int column) {
        if (line <= 0) return open(path);
        const text::Position at{line - 1, std::max(column - 1, 0)};
        go_to({path, {at, at}});
    };
}

} // namespace

FolderParts::FolderParts(std::string folder, const std::string& start, const FolderHooks& hooks) : root(std::move(folder)) {
    if (!root.empty()) add_folder_views(hooks);
    const std::string& place = root.empty() ? start : root;
    servers = std::make_unique<lsp::Servers>(
        place, lsp::Servers::Hooks{hooks.problems_changed, [] { platform::repaint(); }, hooks.edit_files});
    problems = std::make_unique<lsp::ProblemsView>(*servers, place, hooks.go_to);
    terminals = std::make_unique<terminal::Terminals>(
        place, terminal::Terminals::Hooks{[show = hooks.show_terminal] { show(false); }, hooks.ran, open_place(hooks)});
}

void FolderParts::add_folder_views(const FolderHooks& hooks) {
    index = std::make_unique<project::Index>(root, hooks.changed_on_disk);
    repositories = std::make_unique<git::Repositories>(root, [] { platform::repaint(); });
    changes = std::make_unique<git::ChangesView>(*repositories, hooks.show_changes);
    changes->on_open_file(hooks.open);
    changes->on_unsaved({hooks.typed_texts, hooks.save_texts});
    // A place in the tree is found by its path, so the terminal opens there.
    const auto open_terminal = [this, show = hooks.show_terminal](const std::string& place) {
        show(true);
        terminals->add(place);
    };
    files = std::make_unique<project::FilesView>(
        *index, project::FilesView::Hooks{hooks.look_at, hooks.moved, hooks.deleted, open_terminal,
                                          [this](const std::string& path) { return badge_of(*repositories, path); }});
    search = std::make_unique<project::SearchView>(
        *index, project::SearchView::Hooks{
                    [go_to = hooks.go_to](const std::string& path, text::Range range) { go_to({path, range}); }, hooks.unsaved_text,
                    [edit = hooks.edit_open_file](const std::string& path, const std::vector<std::pair<text::Range, std::string>>& edits) {
                        return edit({path, edits});
                    },
                    hooks.typed_texts});
}

} // namespace guoi::window
