// Moving files with the mouse.
#include "look/icons.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/file_work.hpp"
#include "project/files_state.hpp"
#include "project/listing.hpp"

#include <bamboo/core/dragdrop.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace guoi::project {

using bamboo::Element;
using bamboo::px;

namespace {

// In front of a path: says that a file of the tree is dragged, not a tab.
constexpr std::string_view kFile = "file\n";
constexpr float kHoverTime = 0.6f;  // over a closed folder until it opens
constexpr float kRollTime = 0.016f; // between two steps at the upper or lower end
constexpr float kEdge = 24;         // so near to the end the list moves on,
constexpr float kFastest = 14;      // by so much in each step at the very end

std::string key_of(const std::string& path) { return std::string(kFile) + path; }

std::string path_of(std::string_view key) { return key.starts_with(kFile) ? std::string(key.substr(kFile.size())) : std::string(); }

// A press alone is not a drag yet, it may become a click.
std::string file_in_the_air() {
    using bamboo::DragSession;
    if (!bamboo::dragdrop::active()) return {};
    const bool moved = std::fabs(bamboo::dragdrop::dx()) > DragSession::kThreshold || std::fabs(bamboo::dragdrop::dy()) > DragSession::kThreshold;
    return moved ? path_of(bamboo::dragdrop::item()) : std::string();
}

// A file, and the word in an empty folder, stand for the folder they are in.
std::string folder_of(const Tree::Row& row) {
    if (!row.entry) return row.folder;
    return row.entry->folder ? row.entry->path : parent_of(row.entry->path);
}

// Lies over a row: as a border of the row itself it would push the name aside.
Element ring(look::Color colour) {
    return bamboo::div().absolute().left(0).top(0).right(0).bottom(0).rounded(7).border(1, colour).ignore_pointer();
}

} // namespace

// The row itself stays where it is. What bamboui moves with the pointer is the
// element with the name of the dragged thing, and that is the label below then.
void FilesView::State::make_draggable(Element& out, const Entry& entry) {
    const std::string name = key_of(entry.path);
    out.key(name);
    if (dragged != entry.path) out.drag_item(name);
    else out.opacity(0.5f);
}

// Beside the pointer, so that the folder under it can be seen.
Element FilesView::State::drag_label() {
    const auto place = tree.place_of(dragged);
    const bool folder = place && tree.rows()[*place].entry->folder;
    const float left = bamboo::dragdrop::x() - bamboo::dragdrop::dx() - list.box().x + 14;
    const float top = bamboo::dragdrop::y() - bamboo::dragdrop::dy() - list.box().y + 10;
    Element out = bamboo::div().absolute().left(left).top(top).h(px(look::kRow)).flex_row().items_center().gap(6).px(8);
    out.rounded(6).bg(look::tokens().lift).border(1, look::tokens().edge).drag_item(key_of(dragged)).ignore_pointer();
    out.child(folder ? look::icon("Folder", 16, look::tokens().soft) : look::file_icon(name_of(dragged)));
    return out.child(look::label(name_of(dragged), look::tokens().text));
}

void FilesView::State::accept_drops(Element& out, const std::string& folder) {
    out.drop_target(std::string(kFile) + "*", [weak = weak_from_this(), folder](const bamboo::DropEvent& drop) {
        const auto state = weak.lock();
        if (state) state->move_into(path_of(drop.item), folder, false);
    });
}

// The folder that gets the file, and quieter what is in it already.
void FilesView::State::mark_target(Element& out, const std::string& path) {
    if (drop_to.empty()) return;
    const look::Color colour = look::tokens().here;
    // The project folder itself has no row, so the whole list is marked.
    if (path == index.root() && path == drop_to) out.bg(bamboo::with_alpha(colour, 0.08f)).rounded(7);
    else if (path == drop_to) out.bg(bamboo::with_alpha(colour, 0.16f)).hover_style(out.style()).child(ring(colour));
    else if (drop_to != index.root() && is_inside(path, drop_to)) out.bg(bamboo::with_alpha(colour, 0.08f)).hover_style(out.style());
}

// Where the file goes when the button is let go now. Empty when it stays.
// Worked out from the places on the screen: bamboui looks for a target only when
// the pointer moves, but the list also rolls on under a pointer that rests.
std::string FilesView::State::drop_folder() {
    if (dragged.empty()) return {};
    const auto number = list.number_at(*ui, bamboo::dragdrop::x(), bamboo::dragdrop::y());
    if (!number) return {};
    const auto place = place_at(*number);
    const std::string folder = place && *place < tree.rows().size() ? folder_of(tree.rows()[*place]) : index.root();
    return folder == parent_of(dragged) || is_inside(folder, dragged) ? std::string() : folder;
}

// The one under the pointer, if there is one that could take the file.
std::string FilesView::State::closed_folder() {
    const auto place = drop_to.empty() ? std::nullopt : tree.place_of(drop_to);
    return place && !tree.rows()[*place].open ? drop_to : std::string();
}

void FilesView::State::follow_drag() {
    dragged = file_in_the_air();
    drop_to = drop_folder();
    if (dragged.empty()) {
        about_to_open.clear();
        return;
    }
    roll();
    if (const std::string folder = closed_folder(); folder != about_to_open) open_after_a_rest(folder);
}

// The list moves on while the pointer is at its upper or lower end. As long as
// something is dragged this looks again and again by itself: a move inside one
// row draws nothing, so nobody would tell.
void FilesView::State::roll() {
    if (rolling) return;
    rolling = true;
    platform::after(kRollTime, [weak = weak_from_this()] {
        const auto state = weak.lock();
        if (!state) return;
        state->rolling = false;
        if (!bamboo::dragdrop::active()) return;
        const float next = state->top_after_a_step();
        if (next == state->ui->scroll_offset(state->key)) return state->roll();
        state->ui->set_scroll_offset(state->key, next);
        platform::repaint(); // and the drawing goes on with the next step
    });
}

// Faster the nearer the pointer is to the end.
float FilesView::State::top_after_a_step() const {
    const bamboo::Rect& box = list.box();
    const float y = bamboo::dragdrop::y();
    const float above = std::clamp((box.y + kEdge - y) / kEdge, 0.0f, 1.0f);
    const float below = std::clamp((y - box.y - box.h + kEdge) / kEdge, 0.0f, 1.0f);
    const float most = std::max(static_cast<float>(tree.last_rows().size()) * look::kRow - box.h, 0.0f);
    return std::clamp(ui->scroll_offset(key) + (below - above) * kFastest, 0.0f, most);
}

// A closed folder opens when the pointer rests on it.
void FilesView::State::open_after_a_rest(const std::string& folder) {
    about_to_open = folder;
    if (folder.empty()) return;
    platform::after(kHoverTime, [weak = weak_from_this(), folder] {
        const auto state = weak.lock();
        if (!state || state->about_to_open != folder || !bamboo::dragdrop::active()) return;
        state->tree.set_open(folder, true);
        platform::repaint();
    });
}

// A hand that slips moves a file too, so there is a way back.
void FilesView::State::offer_back(const std::string& from, const std::string& to) {
    const std::string folder = parent_of(to) == index.root() ? "the top" : name_of(parent_of(to));
    look::say_with_action(name_of(to) + " is in " + folder + " now", false, "Move back", [weak = weak_from_this(), from, to] {
        if (const auto state = weak.lock()) state->move_into(to, parent_of(from), true);
    });
}

void FilesView::State::move_into(const std::string& from, const std::string& folder, bool back) {
    if (from.empty() || folder == parent_of(from) || is_inside(folder, from)) return;
    const std::string to = path_in(folder, name_of(from));
    platform::in_background([from, to] { return move_file(from, to); },
                            [weak = weak_from_this(), from, to, folder, back](const platform::Result<platform::Done>& result) {
                                const auto state = weak.lock();
                                if (!state) return;
                                if (!result) return look::say(name_of(from) + " stays where it is. " + result.reason(), true);
                                state->renamed(from, to);
                                if (!back) state->offer_back(from, to);
                                if (folder != state->index.root()) state->tree.set_open(folder, true);
                                state->choose(to, false);
                                state->to_reveal = to;
                            });
}

} // namespace guoi::project
