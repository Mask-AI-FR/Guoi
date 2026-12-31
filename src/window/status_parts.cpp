#include "window/status_parts.hpp"

#include "lsp/servers_view.hpp"
#include "text/columns.hpp"
#include "window/menus.hpp"
#include "window/view_actions.hpp"

#include <string>

namespace guoi::window {

namespace {

// People count signs; the text counts bytes. Asked for each picture, also in a
// line of some megabytes: so only what is no plain letter gets a closer look.
int column_for_people(const text::Text& text, text::Position at) {
    const std::size_t start = text.line_start(at.line);
    const std::string before = text.slice(start, start + static_cast<std::size_t>(at.column));
    const auto plain = [&before](std::size_t byte) { return byte >= before.size() || static_cast<unsigned char>(before[byte]) < 0x80; };
    int column = 1;
    for (std::size_t byte = 0; byte < before.size(); ++column) {
        // With another plain one behind it, a letter carries no accent.
        if (plain(byte) && plain(byte + 1)) ++byte;
        else byte = static_cast<std::size_t>(text::next_character(before, static_cast<int>(byte)));
    }
    return column;
}

std::string counted(int count, const char* one, const char* many) { return std::to_string(count) + " " + (count == 1 ? one : many); }

// "main ↑2 ↓1": two commits to push, one to pull. Or what takes a while.
std::string branch_words(const git::Repository& repository) {
    if (std::string doing = repository.doing(); !doing.empty()) return doing;
    const git::Status& status = repository.status();
    std::string out = status.branch;
    if (status.ahead > 0) out += " ↑" + std::to_string(status.ahead);
    if (status.behind > 0) out += " ↓" + std::to_string(status.behind);
    return out;
}

void add_git(WindowState& state, StatusBar& bar) {
    FolderParts& parts = state.workspace->parts();
    const auto repository = parts.repositories ? parts.repositories->current() : nullptr;
    if (!repository || !repository->status().known) return;
    // With several projects in one folder a branch alone does not say whose it is.
    const std::string whose = parts.repositories->all().size() > 1 ? repository->name() + ": " : std::string();
    bar.branch = StatusPart{.words = whose + branch_words(*repository), .icon = "BranchFork2",
                            .tip = state.keys.tip("Branches, push and pull", "view.branches"), .click = [&state](float) { show_branches(state); }};
    const int changed = static_cast<int>(repository->status().files.size());
    const std::string words = changed == 0 ? "No changes" : counted(changed, "file changed", "files changed");
    bar.changes = StatusPart{.words = words, .tip = state.keys.tip("Show the changes", "view.changes"), .click = [&state](float) { show_changes(state); }};
}

void add_text(WindowState& state, StatusBar& bar) {
    TextFile* file = state.workspace->files().current_text();
    if (!file) return;
    const text::Position at = file->view().caret();
    const std::string column = std::to_string(column_for_people(file->text(), at));
    bar.place = StatusPart{.words = "Line " + std::to_string(at.line + 1) + ", column " + column,
                           .tip = state.keys.tip("Go to a line", "go.line"), .click = [&state](float) { state.palette.open(":"); }};
    bar.language = StatusPart{.words = file->language().name, .tip = state.keys.tip("Choose the language", "file.language"), .click = [&state](float) { choose_language(state); }};
    const auto help = lsp::server_line(state.ui, *state.workspace->parts().servers, file->language());
    if (!help) return;
    bar.smart_help = StatusPart{.words = help->words, .icon = std::string(help->icon), .tip = help->tip};
    if (help->click) bar.smart_help->click = [click = help->click](float) { click(); };
}

// "No problems" is only true when somebody looked for them. Without smart help
// for this language nobody does, and the list behind the word says why.
std::string problem_words(const WindowState& state, int problems) {
    if (problems > 0) return counted(problems, "problem", "problems");
    TextFile* file = state.workspace->files().current_text();
    const bool looked = file && state.workspace->parts().servers->info(file->language()).state == lsp::State::ready;
    return looked ? "No problems" : "Problems";
}

} // namespace

StatusBar status_now(WindowState& state) {
    StatusBar out;
    add_git(state, out);
    const int problems = state.workspace->parts().problems->count();
    const std::string words = problem_words(state, problems);
    if (!state.workspace->root().empty() || problems > 0) {
        out.problems = StatusPart{.words = words, .tip = state.keys.tip("Show the problems", "view.problems"), .click = [&state](float) { state.workspace->show_side(SideView::problems); }};
    }
    add_text(state, out);
    return out;
}

} // namespace guoi::window
