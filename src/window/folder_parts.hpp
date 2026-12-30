// The parts that belong to one open folder: its files, its Git, the language
// servers, the terminals. They come together and go together.
#pragma once

#include "git/changes_view.hpp"
#include "git/repositories.hpp"
#include "lsp/problems_view.hpp"
#include "lsp/servers.hpp"
#include "project/files_view.hpp"
#include "project/index.hpp"
#include "project/search_view.hpp"
#include "terminal/terminals.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::window {

// What the parts ask of the window.
struct FolderHooks {
    std::function<void(const std::string& path)> look_at; // a click in the tree
    std::function<void(const std::string& path)> open;
    std::function<void(const lsp::Place&)> go_to;
    std::function<void(const std::string& path)> show_changes; // of one file
    std::function<void(const std::string& from, const std::string& to)> moved;
    std::function<void(const std::string& path)> deleted;
    std::function<void(const std::vector<std::string>&)> changed_on_disk; // empty: anything
    std::function<std::optional<text::Text>(const std::string& path)> unsaved_text;
    std::function<std::vector<std::string>()> typed_texts; // files with words that are not on disk yet
    std::function<void(const std::vector<std::string>& paths, std::function<void(bool saved)> then)> save_texts;
    std::function<bool(const lsp::FileEdit&)> edit_open_file; // false: it is not open
    std::function<bool(const std::vector<lsp::FileEdit>&)> edit_files;
    std::function<void(const std::string& path)> problems_changed;
    std::function<void(bool)> show_terminal;
    std::function<void(int code)> ran;
};

struct FolderParts {
    // `folder` is empty when only single files are open; `start` is where
    // terminals and language servers begin then.
    FolderParts(std::string folder, const std::string& start, const FolderHooks& hooks);

    std::string root;
    std::unique_ptr<project::Index> index; // these five only with a folder
    std::unique_ptr<project::FilesView> files;
    std::unique_ptr<project::SearchView> search;
    std::unique_ptr<git::Repositories> repositories;
    std::unique_ptr<git::ChangesView> changes;
    std::unique_ptr<lsp::Servers> servers;
    std::unique_ptr<lsp::ProblemsView> problems;
    std::unique_ptr<terminal::Terminals> terminals;

private:
    void add_folder_views(const FolderHooks& hooks);
};

} // namespace guoi::window
