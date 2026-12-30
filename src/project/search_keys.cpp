// The search with the keyboard alone.
#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/search_state.hpp"

#include <algorithm>

namespace guoi::project {

namespace {

constexpr int kReleased = 0;

bool is_enter(int pressed) { return pressed == keys::kEnter || pressed == keys::kNumberPadEnter; }

// Without Shift it belongs to the code: "Replace in this file" works from here too.
bool is_replace_key(int pressed, int mods) { return pressed == 'H' && mods == (keys::kCtrl | keys::kShift); }

} // namespace

// Long because every key has its line here, and nothing else.
bool SearchView::State::on_field_key(int pressed, int mods) {
    if (mods == keys::kAlt && pressed == 'C') return turn_over(&text::SearchFor::match_case), true;
    if (mods == keys::kAlt && pressed == 'W') return turn_over(&text::SearchFor::whole_word), true;
    if (mods == keys::kAlt && pressed == 'R') return turn_over(&text::SearchFor::pattern), true;
    if (is_replace_key(pressed, mods)) return show_replacing(!replaces), true;
    if (mods == keys::kCtrl && is_enter(pressed)) return ask_to_replace_all(), true;
    if (pressed == keys::kTab) return tab_in_words(mods);
    if (mods != 0) return false;
    if (pressed == keys::kDown) return go_to_list(), true;
    if (!is_enter(pressed)) return false;
    // Somebody who presses Enter does not want to wait for the pause.
    const bool list_is_right = phase == Phase::resting && !answer.results.empty();
    if (list_is_right) go_to_list();
    else if (phase != Phase::replacing && !question.wanted.words.empty()) ask_now();
    return true;
}

// Old words, Tab, new words, as in the find bar of a file. The switches between
// the two fields are in nobody's way: they have keys of their own. Everywhere
// else Tab goes on to what comes next.
bool SearchView::State::tab_in_words(int mods) {
    const bool back = mods == keys::kShift;
    if (!replaces || (mods != 0 && !back)) return false;
    if (ui->focused_edit_key() != field_key(back ? "replacement" : "words")) return false;
    write_in(back ? Typing::words : Typing::replacement);
    return true;
}

// Long because every key has its line here, and nothing else.
bool SearchView::State::on_key(int pressed, int action, int mods) {
    if (action == kReleased || answer.results.empty()) return false;
    if (pressed == keys::kTab) return look::next_control(*ui, mods == keys::kShift), true;
    if (mods == keys::kCtrl && is_enter(pressed)) {
        if (chosen) replace(*chosen);
        return true;
    }
    if (is_replace_key(pressed, mods)) return show_replacing(!replaces), true;
    if (mods != 0) return false;
    const auto now = chosen ? static_cast<std::ptrdiff_t>(answer.results.number_of(*chosen)) : -1;
    const auto page = static_cast<std::ptrdiff_t>(list.rows_per_page());
    switch (pressed) {
    case keys::kDown: step_to(now + 1); return true;
    // Above the first row there is the field.
    case keys::kUp: now > 0 ? step_to(now - 1) : go_to_words(); return true;
    case keys::kPageDown: step_to(now + page); return true;
    case keys::kPageUp: step_to(now - page); return true;
    case keys::kHome: step_to(0); return true;
    case keys::kEnd: step_to(static_cast<std::ptrdiff_t>(answer.results.rows()) - 1); return true;
    case keys::kEscape: go_to_words(); return true;
    default: break;
    }
    return chosen && on_row_key(pressed, *chosen);
}

bool SearchView::State::on_row_key(int pressed, const Results::Row& row) {
    const bool open = answer.results.files()[row.file].open;
    if (is_enter(pressed)) return click(row), by_keyboard = true;
    if (pressed == keys::kRight && !row.hit) {
        if (open) step_to(static_cast<std::ptrdiff_t>(answer.results.number_of(row)) + 1);
        else open_or_close(row.file, true);
        return true;
    }
    if (pressed == keys::kLeft && row.hit) return step_to(static_cast<std::ptrdiff_t>(answer.results.number_of({row.file, std::nullopt}))), true;
    if (pressed == keys::kLeft) return open_or_close(row.file, false), true;
    return false;
}

void SearchView::State::step_to(std::ptrdiff_t number) {
    const auto last = static_cast<std::ptrdiff_t>(answer.results.rows()) - 1;
    const auto wanted = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(number, 0, last));
    chosen = answer.results.row(wanted);
    by_keyboard = true;
    list.reveal(*ui, wanted, answer.results.rows());
    platform::repaint();
}

void SearchView::State::open_or_close(std::size_t file, bool open) {
    answer.results.set_open(file, open);
    platform::repaint();
}

void SearchView::State::go_to_list() {
    if (answer.results.empty()) return;
    // The first match, not the file above it: that is what Enter should open.
    const std::size_t start = chosen ? answer.results.number_of(*chosen) : 1;
    step_to(static_cast<std::ptrdiff_t>(start));
    ui->request_focus(key);
}

void SearchView::State::go_to_words() { ui->focus_edit(field_key("words")); }

} // namespace guoi::project
