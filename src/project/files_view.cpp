#include "project/files_view.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/files_state.hpp"
#include "project/listing.hpp"

#include <string_view>
#include <utility>
#include <vector>

namespace guoi::project {

using bamboo::Element;
using bamboo::Ui;

FilesView::State::State(Index& project, Hooks callbacks)
    : index(project), hooks(std::move(callbacks)), tree(project), key("files " + project.root()), list(key) {}

Element FilesView::State::build(Ui& now) {
    ui = &now;
    if (std::exchange(wants_keyboard, false)) come_in();
    follow_changes();
    follow_drag();
    const std::vector<Tree::Row>& rows = tree.rows();
    if (!naming && rows.size() == 1 && rows[0].note == Tree::Row::Note::empty) return empty_page();
    field_at = field_place();
    watch_field();
    Element out = list.build(now, row_count(), [this](std::size_t number) { return row(number); });
    const std::weak_ptr<State> weak = weak_from_this();
    out.key(key).focusable();
    out.on_key([weak](int pressed, int action, int mods) {
        const auto state = weak.lock();
        return state && state->on_key(pressed, action, mods);
    });
    out.on_char([weak](unsigned letter) {
        const auto state = weak.lock();
        return state && state->on_letter(letter);
    });
    // Below the last row: the project folder itself is meant.
    out.on_right_click([weak](float, float) {
        const auto state = weak.lock();
        if (state) state->open_menu(state->index.root(), state->ui->pointer_position().x, state->ui->pointer_position().y);
    });
    accept_drops(out, index.root());
    mark_target(out, index.root());
    // Around the list, because the label of a dragged file must not scroll with it.
    Element page = bamboo::div().flex_col().grow().min_h(bamboo::px(0)).child(std::move(out));
    if (!dragged.empty()) page.child(drag_label());
    return page;
}

Element FilesView::State::empty_page() {
    look::Button button;
    button.words = "New file";
    button.icon = "FileAdd";
    button.click = [weak = weak_from_this()] {
        if (const auto state = weak.lock()) state->name_new(Naming::What::file, state->index.root());
    };
    return look::empty_state(*ui, "FolderOpen", "This folder is empty", button);
}

// Files come and go while somebody looks at the tree. What they look at stays
// where it is, unless they are at the very top.
void FilesView::State::follow_changes() {
    if (tree.stale()) {
        const std::size_t top = list.first_seen(*ui);
        const std::vector<Tree::Row>& before = tree.last_rows();
        const std::string path = top > 0 && top < before.size() && before[top].entry ? before[top].entry->path : std::string();
        const auto now = path.empty() ? std::nullopt : tree.place_of(path);
        if (now) list.shift(*ui, static_cast<std::ptrdiff_t>(*now) - static_cast<std::ptrdiff_t>(top));
    }
    if (to_reveal.empty()) return;
    if (const auto place = tree.place_of(to_reveal)) {
        list.reveal(*ui, *place, row_count());
        to_reveal.clear();
    }
}

void FilesView::State::choose(const std::string& path, bool with_keyboard) {
    chosen = path;
    by_keyboard = with_keyboard;
    if (with_keyboard) to_reveal = path;
    platform::repaint();
}

// A name that is being typed is still taken, but this row stays the chosen one.
void FilesView::State::point_at(const std::string& path) {
    if (naming) naming->went_on = true;
    choose(path, false);
}

void FilesView::State::open(const Entry& entry) {
    if (entry.folder) tree.set_open(entry.path, !tree.is_open(entry.path));
    else if (hooks.open) hooks.open(entry.path);
    platform::repaint();
}

void FilesView::State::take_keyboard() {
    if (ui) ui->request_focus(key);
}

// Something outside the tree has it: a text, a menu, a list.
bool FilesView::State::keyboard_elsewhere() const {
    if (!ui) return false;
    const std::string_view field = ui->focused_edit_key(), surface = ui->focused_surface_key();
    return (!field.empty() && field != field_key()) || (!surface.empty() && surface != key);
}

void FilesView::State::come_in() {
    take_keyboard();
    if (is_inside(open_file, index.root())) {
        tree.open_above(open_file); // somebody may have closed them since
        choose(open_file, true);
    } else if (chosen_place()) {
        choose(chosen, true);
    } else {
        step_to(0);
    }
}

void FilesView::State::renamed(const std::string& from, const std::string& to) {
    tree.moved(from, to);
    std::vector<std::string*> places = {&chosen, &open_file};
    if (naming) places.insert(places.end(), {&naming->folder, &naming->from});
    for (std::string* path : places) {
        if (is_inside(*path, from)) *path = to + path->substr(from.size());
    }
    if (hooks.moved) hooks.moved(from, to);
    index.touched({from, to});
}

FilesView::FilesView(Index& index, Hooks hooks) : m_state(std::make_shared<State>(index, std::move(hooks))) {}
FilesView::~FilesView() = default;

Element FilesView::build(Ui& ui) { return m_state->build(ui); }

void FilesView::show(const std::string& path) {
    m_state->index.opened(path);
    if (m_state->open_file == path) return;
    m_state->open_file = path;
    m_state->tree.open_above(path);
    m_state->choose(path, false);
    m_state->to_reveal = path;
}

void FilesView::focus() {
    // The tree may not be on screen yet, so the next drawing does it.
    m_state->wants_keyboard = true;
    platform::repaint();
}

void FilesView::new_file() { m_state->name_new(Naming::What::file, m_state->folder_for_new()); }
void FilesView::new_folder() { m_state->name_new(Naming::What::folder, m_state->folder_for_new()); }

} // namespace guoi::project
