// The tree with the keyboard alone.
#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "project/files_state.hpp"
#include "project/fit.hpp"
#include "project/listing.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::project {

namespace {

constexpr int kReleased = 0;
constexpr int kMenuKey = 348;
constexpr int kF2 = keys::kF1 + 1, kF10 = keys::kF1 + 9;
// Letters typed faster than this one after the other belong together.
constexpr auto kPause = std::chrono::milliseconds(900);

} // namespace

const Entry* FilesView::State::chosen_entry() {
    const auto place = chosen_place();
    return place ? tree.rows()[*place].entry : nullptr;
}

// Long because every key has its line here, and nothing else.
bool FilesView::State::on_key(int pressed, int action, int mods) {
    if (action == kReleased || naming) return false;
    const auto place = chosen_place();
    if (pressed == kMenuKey || (pressed == kF10 && mods == keys::kShift)) {
        const float below = place ? list.top_of(*ui, *place) + look::kRow : list.box().y;
        open_menu(place ? chosen : index.root(), list.box().x + 24, below);
        return true;
    }
    if (pressed == keys::kTab) {
        look::next_control(*ui, mods == keys::kShift);
        return true;
    }
    if (mods != 0) return false;
    const auto now = place ? static_cast<std::ptrdiff_t>(*place) : -1;
    const auto page = static_cast<std::ptrdiff_t>(list.rows_per_page());
    const Entry* entry = chosen_entry();
    switch (pressed) {
    case keys::kDown: step_to(now + 1); return true;
    case keys::kUp: step_to(std::max<std::ptrdiff_t>(now - 1, 0)); return true;
    case keys::kPageDown: step_to(now + page); return true;
    case keys::kPageUp: step_to(std::max<std::ptrdiff_t>(now - page, 0)); return true;
    case keys::kHome: step_to(0); return true;
    case keys::kEnd: step_to(static_cast<std::ptrdiff_t>(tree.rows().size()) - 1); return true;
    default: break;
    }
    if (!entry) return false;
    switch (pressed) {
    case keys::kRight: step_right(*place); return true;
    case keys::kLeft: step_left(*place); return true;
    case keys::kEnter:
    case keys::kNumberPadEnter: open(*entry); return true;
    case keys::kDelete: ask_to_delete(chosen); return true;
    case kF2: name_again(chosen); return true;
    default: return false;
    }
}

// Notes have no name to stand on, so the next row with one is taken: further on
// in the same direction, or back at the end.
void FilesView::State::step_to(std::ptrdiff_t number) {
    const std::vector<Tree::Row>& rows = tree.rows();
    if (rows.empty()) return;
    const auto last = static_cast<std::ptrdiff_t>(rows.size()) - 1;
    const auto place = chosen_place();
    const std::ptrdiff_t way = place && number < static_cast<std::ptrdiff_t>(*place) ? -1 : 1;
    std::ptrdiff_t at = std::clamp<std::ptrdiff_t>(number, 0, last);
    while (at >= 0 && at <= last && !rows[static_cast<std::size_t>(at)].entry) at += way;
    if (at > last) at = last;
    while (at >= 0 && !rows[static_cast<std::size_t>(at)].entry) --at;
    if (at >= 0) choose(rows[static_cast<std::size_t>(at)].entry->path, true);
}

void FilesView::State::step_right(std::size_t place) {
    const std::vector<Tree::Row>& rows = tree.rows();
    const Tree::Row& row = rows[place];
    if (!row.entry->folder) return;
    if (!row.open) return open(*row.entry);
    // An empty folder has nothing to go to, and one that is still being read not yet.
    const std::size_t next = place + 1;
    if (next < rows.size() && rows[next].entry && rows[next].depth > row.depth) step_to(static_cast<std::ptrdiff_t>(next));
}

void FilesView::State::step_left(std::size_t place) {
    const Tree::Row& row = tree.rows()[place];
    if (row.open) open(*row.entry);
    else if (const std::string above = parent_of(row.entry->path); above != index.root()) choose(above, true);
}

bool FilesView::State::on_letter(char32_t letter) {
    if (naming || letter < ' ') return false;
    const auto now = std::chrono::steady_clock::now();
    if (now - last_letter > kPause) letters.clear();
    const Entry* entry = chosen_entry();
    if (letter == ' ' && letters.empty()) {
        if (entry) open(*entry);
        return entry != nullptr;
    }
    last_letter = now;
    const std::string one = text::encode(letter);
    // The same letter again: on to the next name with it.
    const bool again = letters == one;
    if (!again) letters += one;
    jump_to_name(chosen_place().value_or(0) + (again || letters == one ? 1 : 0));
    return true;
}

// The next name that begins with the letters, from the row `start` on and then
// from the top.
void FilesView::State::jump_to_name(std::size_t start) {
    const Fit fit(letters);
    const std::vector<Tree::Row>& rows = tree.rows();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Tree::Row& row = rows[(start + i) % rows.size()];
        if (row.entry && fit.whole(row.entry->name) != Fit::Whole::no) return choose(row.entry->path, true);
    }
}

} // namespace guoi::project
