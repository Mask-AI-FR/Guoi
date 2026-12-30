// Names typed right in the tree: of a new file, a new folder, or a new name for
// something that is there.
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/file_work.hpp"
#include "project/files_state.hpp"
#include "project/listing.hpp"

#include <algorithm>
#include <utility>

namespace guoi::project {

using bamboo::Element;
using bamboo::div;
using bamboo::px;
using look::tokens;

namespace {

std::string trimmed(const std::string& text) {
    const std::size_t start = text.find_first_not_of(" \t");
    if (start == std::string::npos) return {};
    return text.substr(start, text.find_last_not_of(" \t") - start + 1);
}

// "orders" of "orders.py": what somebody mostly wants to change. All of
// ".gitignore", and all of a folder.
std::size_t stem_of(const std::string& name, bool folder) {
    const std::size_t dot = name.rfind('.');
    return folder || dot == std::string::npos || dot == 0 ? name.size() : dot;
}

// Everything that has to be there for `path`, from `folder` on.
std::vector<std::string> steps_to(const std::string& path, const std::string& folder) {
    std::vector<std::string> steps;
    for (std::string at = path; at.size() > folder.size(); at = parent_of(at)) steps.push_back(at);
    return steps;
}

// "docs/" typed as the name of a file is a folder.
bool makes_folder(const Naming& naming, const std::string& name) {
    return naming.what == Naming::What::folder || (naming.what == Naming::What::file && name.ends_with('/'));
}

platform::Result<platform::Done> carry_out(const Naming& naming, const std::string& path, bool folder) {
    if (naming.what == Naming::What::new_name) return move_file(naming.from, path);
    return folder ? make_folder(path) : make_file(path);
}

} // namespace

std::string FilesView::State::folder_for_new() {
    const Entry* entry = chosen_entry();
    if (!entry) return index.root();
    return entry->folder ? entry->path : parent_of(entry->path);
}

void FilesView::State::name_new(Naming::What what, const std::string& folder) {
    if (folder != index.root()) tree.set_open(folder, true);
    tree.open_above(folder);
    naming = Naming{};
    naming->what = what;
    naming->folder = folder;
    platform::repaint();
}

void FilesView::State::name_again(const std::string& path) {
    if (path == index.root()) return;
    naming = Naming{};
    naming->what = Naming::What::new_name;
    naming->folder = parent_of(path);
    naming->from = path;
    naming->typed = name_of(path);
    platform::repaint();
}

// A new file gets its field right under its folder, where it is seen even when
// the folder is long.
std::optional<FilesView::State::FieldPlace> FilesView::State::field_place() {
    if (!naming) return std::nullopt;
    if (naming->what == Naming::What::new_name) {
        const auto place = tree.place_of(naming->from);
        return place ? std::optional<FieldPlace>({*place, true}) : std::nullopt;
    }
    // A folder that was made a moment ago may have no row yet: then at the top.
    const auto folder = tree.place_of(naming->folder);
    const std::size_t place = folder ? *folder + 1 : 0;
    const std::vector<Tree::Row>& rows = tree.rows();
    return FieldPlace{place, place < rows.size() && rows[place].note == Tree::Row::Note::empty};
}

// Runs at each drawing. Gives a new field the keyboard, and takes the name when
// somebody goes on somewhere else, as a file manager does.
void FilesView::State::watch_field() {
    if (!naming) return;
    if (!naming->placed) {
        naming->placed = true;
        if (field_at) list.reveal(*ui, field_at->row, row_count());
        const bool folder = naming->what == Naming::What::new_name && tree.is_open(naming->from);
        look::fill_field(*ui, field_key(), naming->typed, 0, stem_of(naming->typed, folder));
        return;
    }
    const bool has_keyboard = ui->focused_edit_key() == field_key();
    if (has_keyboard) naming->had_keyboard = true;
    if (has_keyboard || naming->busy || !naming->had_keyboard) return;
    platform::on_window([weak = weak_from_this()] {
        const auto state = weak.lock();
        if (state && state->naming && state->ui->focused_edit_key() != state->field_key()) state->accept_name(true);
    });
}

Element FilesView::State::field_row() {
    const auto above = tree.place_of(naming->folder);
    const int depth = above ? tree.rows()[*above].depth + 1 : 0;
    const bool again = naming->what == Naming::What::new_name;
    const bool folder = naming->what == Naming::What::folder || (again && tree.rows()[field_at->row].entry->folder);
    look::Field field;
    field.key = field_key();
    field.value = naming->typed;
    field.hint = folder ? "Folder name" : "File name";
    field.height = 24;
    field.problem = naming->trouble;
    const std::weak_ptr<State> weak = weak_from_this();
    field.change = [weak](const std::string& text) {
        if (const auto state = weak.lock()) state->typed(text);
    };
    field.enter = [weak] {
        if (const auto state = weak.lock()) state->accept_name(false);
    };
    field.escape = [weak] {
        if (const auto state = weak.lock()) state->drop_name();
    };
    Element out = div().flex_row().items_center().h(px(look::kRow)).gap(6).shrink(0);
    out.pl((folder ? 23.0f : 9.0f) + step_in(depth));
    // "docs/" makes a folder too.
    const bool becomes_folder = folder || (!again && naming->typed.ends_with('/'));
    out.child(becomes_folder ? look::icon("Folder", 16, tokens().soft) : look::file_icon(naming->typed));
    Element box = div().flex_col().grow().min_w(px(0)).child(look::field(*ui, field));
    if (!naming->trouble.empty()) {
        Element trouble = div().absolute().left(0).top(26).right(0).index(20).px(9).py(6).rounded(7).bg(tokens().raise);
        trouble.border(1, tokens().edge);
        trouble.child(bamboo::text(naming->trouble).text_size(look::kSmallText).text_color(tokens().error).text_selectable(false));
        box.child(std::move(trouble));
    }
    return out.child(std::move(box));
}

std::string FilesView::State::trouble_with(const std::string& name) {
    const std::string trouble = trouble_with_name(name, naming->what != Naming::What::new_name);
    if (!trouble.empty()) return trouble;
    const std::string path = path_in(naming->folder, name);
    if (path == naming->from) return {};
    const std::vector<Entry>& there = index.folder(naming->folder);
    const bool taken = std::any_of(there.begin(), there.end(), [&](const Entry& entry) { return entry.name == name; });
    return taken ? "This name is already taken" : std::string();
}

void FilesView::State::typed(const std::string& text) {
    if (!naming) return;
    naming->typed = text;
    const std::string name = trimmed(text);
    naming->trouble = name.empty() ? std::string() : trouble_with(name);
    platform::repaint();
}

void FilesView::State::accept_name(bool keyboard_left) {
    if (!naming || naming->busy) return;
    std::string name = trimmed(naming->typed);
    const bool same = naming->what == Naming::What::new_name && name == name_of(naming->from);
    const bool folder = makes_folder(*naming, name);
    if (folder && name.size() > 1 && name.ends_with('/')) name.pop_back();
    const std::string trouble = trouble_with(name);
    if (same || (keyboard_left && !trouble.empty())) return drop_name();
    if (!trouble.empty()) {
        naming->trouble = trouble;
        return platform::repaint();
    }
    naming->busy = true;
    if (folder) naming->what = Naming::What::folder;
    const std::string path = path_in(naming->folder, name);
    platform::in_background([now = *naming, path, folder] { return carry_out(now, path, folder); },
                            [weak = weak_from_this(), path, keyboard_left](const platform::Result<platform::Done>& result) {
                                if (const auto state = weak.lock()) state->finish_name(path, result, keyboard_left);
                            });
}

void FilesView::State::finish_name(const std::string& path, const platform::Result<platform::Done>& result, bool keyboard_left) {
    if (!naming) return;
    if (!result) {
        // The field is no longer looked at when the keyboard went elsewhere.
        if (keyboard_left) {
            look::say(result.reason(), true);
            return drop_name();
        }
        naming->busy = false;
        naming->trouble = result.reason();
        return platform::repaint();
    }
    const Naming done = *std::exchange(naming, std::nullopt);
    if (done.what == Naming::What::new_name) {
        renamed(done.from, path);
    } else {
        index.touched(steps_to(path, done.folder));
        tree.open_above(path);
    }
    choose(path, false);
    to_reveal = path;
    if (!keyboard_left) take_keyboard();
    if (done.what == Naming::What::file && hooks.open) hooks.open(path);
}

void FilesView::State::drop_name() {
    naming.reset();
    take_keyboard();
    platform::repaint();
}

} // namespace guoi::project
