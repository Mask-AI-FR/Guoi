// Names typed right in the tree: of a new file, a new folder, or a new name for
// something that is there.
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/chevron.hpp"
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
    open_field(what, folder);
}

void FilesView::State::name_again(const std::string& path) {
    if (path == index.root()) return;
    open_field(Naming::What::new_name, parent_of(path));
    naming->from = path;
    naming->typed = name_of(path);
}

// What was typed in a field that is still open is taken first, as by a click
// elsewhere.
void FilesView::State::open_field(Naming::What what, const std::string& folder) {
    if (naming) {
        naming->went_on = true;
        accept_name();
    }
    naming = std::make_shared<Naming>();
    naming->what = what;
    naming->folder = folder;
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

bool FilesView::State::at_the_field() const { return ui && ui->focused_edit_key() == field_key(); }

bool FilesView::State::names_a_folder() {
    if (naming->what != Naming::What::new_name) return naming->what == Naming::What::folder;
    return field_at && tree.rows()[field_at->row].entry->folder;
}

// The new field comes into sight and gets the keyboard.
void FilesView::State::begin_typing() {
    naming->placed = true;
    if (field_at) list.reveal(*ui, field_at->row, row_count());
    look::fill_field(*ui, field_key(), naming->typed, 0, stem_of(naming->typed, names_a_folder()));
}

// Runs at each drawing. Takes the name when somebody goes on somewhere else, as a
// file manager does.
void FilesView::State::watch_field() {
    if (!naming) return;
    if (!naming->placed) return begin_typing();
    if (at_the_field()) naming->had_keyboard = true;
    if (at_the_field() || naming->busy || !naming->had_keyboard) return;
    platform::on_window([weak = weak_from_this(), left = naming] {
        const auto state = weak.lock();
        if (state && state->naming == left && !state->at_the_field()) state->accept_name();
    });
}

Element FilesView::State::field_row() {
    const auto above = tree.place_of(naming->folder);
    const int depth = above ? tree.rows()[*above].depth + 1 : 0;
    const bool folder = names_a_folder();
    // One that is there already keeps its arrow, and stays open when it is.
    const Tree::Row* const old = folder && field_at && field_at->instead ? &tree.rows()[field_at->row] : nullptr;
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
        if (const auto state = weak.lock()) state->accept_name();
    };
    field.escape = [weak] {
        const auto state = weak.lock();
        if (!state) return;
        state->close_field();
        state->take_keyboard(); // Escape took it from the field already
    };
    Element out = div().flex_row().items_center().h(px(look::kRow)).gap(6).shrink(0);
    // All of the row belongs to the field: a press beside the words does not end the
    // typing, and the right button does not mean the project folder here.
    out.press_keeps_focus().on_right_click([](float, float) {});
    out.pl((folder ? kBesideChevron : look::kRowRoom) + step_in(depth));
    if (old) out.child(chevron(old->open, kChevron + step_in(depth)));
    const bool looks_like_one = folder || makes_folder(*naming, naming->typed);
    out.child(looks_like_one ? look::icon(old && old->open ? "FolderOpen" : "Folder", 15, tokens().soft) : look::file_icon(naming->typed));
    Element box = div().flex_col().grow().min_w(px(0)).child(look::field(*ui, field));
    if (!naming->trouble.empty()) {
        Element trouble = div().absolute().left(0).top(26).right(0).index(20).px(9).py(6).rounded(7).bg(tokens().lift);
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

void FilesView::State::accept_name() {
    if (!naming || naming->busy) return;
    std::string name = trimmed(naming->typed);
    const bool same = naming->what == Naming::What::new_name && name == name_of(naming->from);
    const bool folder = makes_folder(*naming, name);
    if (folder && name.size() > 1 && name.ends_with('/')) name.pop_back();
    const std::string trouble = trouble_with(name);
    // Whoever went on elsewhere does not look at what is wrong with it.
    if (same || (!trouble.empty() && !at_the_field())) return close_field();
    if (!trouble.empty()) {
        naming->trouble = trouble;
        return platform::repaint();
    }
    send_to_disk(path_in(naming->folder, name), folder);
}

// The field stays until the disk has answered, which may be slow.
void FilesView::State::send_to_disk(const std::string& path, bool folder) {
    naming->busy = true;
    if (folder) naming->what = Naming::What::folder;
    platform::in_background([now = *naming, path, folder] { return carry_out(now, path, folder); },
                            [weak = weak_from_this(), done = naming, path](const platform::Result<platform::Done>& result) {
                                if (const auto state = weak.lock()) state->finish_name(done, path, result);
                            });
}

void FilesView::State::finish_name(const std::shared_ptr<Naming>& done, const std::string& path, const platform::Result<platform::Done>& result) {
    const bool still_open = naming == done; // the disk may be slow, and the next field open by now
    if (!result && still_open && at_the_field()) {
        done->busy = false;
        done->trouble = result.reason();
        return platform::repaint();
    }
    if (still_open) close_field();
    if (!result) return look::say(result.reason(), true); // nobody looks at the field any more
    if (done->what == Naming::What::new_name) renamed(done->from, path);
    else index.touched(steps_to(path, done->folder));
    if (still_open && !done->went_on) show_named(*done, path);
}

void FilesView::State::show_named(const Naming& done, const std::string& path) {
    tree.open_above(path);
    choose(path, false);
    to_reveal = path;
    // Whoever clicked into a text while the name was typed goes on with that one:
    // letters must not end up in a file that came in front of it.
    if (done.what == Naming::What::file && hooks.open && !keyboard_elsewhere()) hooks.open(path);
}

// The tree gets the keyboard from the field, but never from anything else.
void FilesView::State::close_field() {
    if (at_the_field()) take_keyboard();
    naming.reset();
    platform::repaint();
}

} // namespace guoi::project
