// How a row of the tree looks.
#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "project/chevron.hpp"
#include "project/files_state.hpp"
#include "project/listing.hpp"

#include <algorithm>
#include <string>

namespace guoi::project {

using bamboo::Element;

namespace {

constexpr float kIcon = 9;     // where the icon of a file at the top starts
constexpr float kChevron = 5;  // and the chevron of a folder,
constexpr float kFolder = 23;  // and its icon

std::string words_for(const FilesView::Badge& badge) {
    if (badge.is_new) return "new";
    std::string words;
    if (badge.added > 0) words = "+" + std::to_string(badge.added);
    if (badge.removed > 0) words += (words.empty() ? "\u2212" : " \u2212") + std::to_string(badge.removed);
    return words.empty() ? "changed" : words;
}

} // namespace

// Deep folders move in less, so that their names keep some room.
float step_in(int depth) { return static_cast<float>(std::min(depth, 3) * 18 + std::max(depth - 3, 0) * 9); }

std::size_t FilesView::State::row_count() { return tree.rows().size() + (field_at && !field_at->instead ? 1 : 0); }

Element FilesView::State::row(std::size_t number) {
    if (field_at && field_at->row == number) return field_row();
    const bool moved_down = field_at && !field_at->instead && number > field_at->row;
    const Tree::Row& row = tree.rows()[number - (moved_down ? 1 : 0)];
    return row.entry ? entry_row(row) : note_row(row);
}

Element FilesView::State::entry_row(const Tree::Row& row) {
    const Entry& entry = *row.entry;
    const bool has_keyboard = entry.path == chosen && ui->surface_focused(key);
    look::Row out;
    out.words = entry.name;
    out.chosen = entry.path == open_file || has_keyboard;
    out.keyboard = has_keyboard && by_keyboard;
    if (entry.folder) {
        out.icon = row.open ? "FolderOpen" : "Folder";
        out.strong = true;
        out.indent = kFolder + step_in(row.depth);
    } else {
        out.file = entry.name;
        out.indent = kIcon + step_in(row.depth);
        const auto badge = hooks.badge ? hooks.badge(entry.path) : std::nullopt;
        if (badge) out.note = words_for(*badge);
    }
    const std::weak_ptr<State> weak = weak_from_this();
    out.click = [weak, entry] {
        const auto state = weak.lock();
        if (!state) return;
        state->choose(entry.path, false);
        // First the tree, then the window decides whether the text gets the keyboard.
        state->take_keyboard();
        state->open(entry);
    };
    out.menu = [weak, path = entry.path](float x, float y) {
        const auto state = weak.lock();
        if (!state) return;
        state->choose(path, false);
        state->open_menu(path, x, y);
    };
    Element line = look::row(*ui, out);
    if (entry.folder) line.child(chevron(row.open, kChevron + step_in(row.depth)));
    if (entry.ignored) line.opacity(0.7f);
    if (dragged.empty()) look::tip(*ui, line, platform::shown(entry.path));
    make_draggable(line, entry);
    accept_drops(line, entry.folder ? entry.path : parent_of(entry.path));
    mark_target(line, entry.path);
    return line;
}

// What stands in an open folder that has nothing to show.
Element FilesView::State::note_row(const Tree::Row& row) {
    const bool trouble = row.note == Tree::Row::Note::trouble;
    look::Row out;
    out.indent = kIcon + step_in(row.depth);
    out.icon = trouble ? "AlertTriangle" : "FileAdd";
    out.words = trouble ? index.trouble(row.folder) : "New file";
    if (!trouble) {
        out.click = [weak = weak_from_this(), folder = row.folder] {
            if (const auto state = weak.lock()) state->name_new(Naming::What::file, folder);
        };
    }
    Element line = look::row(*ui, out);
    if (trouble) look::tip(*ui, line, out.words);
    else line.opacity(0.8f);
    accept_drops(line, row.folder);
    mark_target(line, row.folder + "/");
    return line;
}

} // namespace guoi::project
