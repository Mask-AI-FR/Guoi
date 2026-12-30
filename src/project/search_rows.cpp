// How the results look: a row for each file, and its matches under it.
#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "project/chevron.hpp"
#include "project/search_state.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <string>

namespace guoi::project {

using bamboo::Element;
using bamboo::TextRun;
using bamboo::px;

namespace {

constexpr float kChevron = 5; // the same places as in the tree of files
constexpr float kFile = 23;
constexpr float kLine = 15;     // the words of a match begin under the icon of their file
constexpr float kLetter = 6.4f; // about the width of one

// A replacement can hold a line break, which has no room in a row.
std::string in_one_line(std::string words) {
    for (std::size_t at; (at = words.find('\n')) != std::string::npos;) words.replace(at, 1, "\u21B5");
    std::ranges::replace(words, '\t', ' ');
    return words;
}

} // namespace

Element SearchView::State::row(std::size_t number) {
    const Results::Row row = answer.results.row(number);
    const bamboo::PointerPosition pointer = ui->pointer_position();
    const bool under_pointer = pointed == number && list.box().contains(pointer.x, pointer.y);
    const bool shows_button = can_replace() && (chosen == row || under_pointer);
    Element out = row.hit ? hit_row(row) : file_row(row);
    if (shows_button) out.child(replace_button(row));
    if (replaces) watch_pointer(out, number);
    return out;
}

look::Row SearchView::State::row_for(const Results::Row& row) {
    look::Row out;
    out.chosen = chosen == row;
    out.keyboard = out.chosen && by_keyboard && ui->surface_focused(key);
    out.click = with_row(row, &State::click);
    return out;
}

// The row is found again by what it is about: another click or a key in the same
// moment may have changed the list since it was drawn.
std::function<void()> SearchView::State::with_row(const Results::Row& row, void (State::*act)(const Results::Row&)) {
    return [weak = weak_from_this(), spot = answer.results.spot_of(row), act] {
        const auto state = weak.lock();
        if (!state) return;
        if (const auto now = state->answer.results.find(spot)) (state.get()->*act)(*now);
    };
}

Element SearchView::State::file_row(const Results::Row& row) {
    const FileHits& file = answer.results.files()[row.file];
    const std::size_t slash = file.shown.rfind('/');
    look::Row out = row_for(row);
    out.words = slash == std::string::npos ? file.shown : file.shown.substr(slash + 1);
    out.file = out.words;
    // Beside a long name only three dots would be left of the folder.
    const bool has_room = static_cast<float>(letters_in(out.words) + 6) * kLetter < row_width();
    if (slash != std::string::npos && has_room) out.place = file.shown.substr(0, slash);
    out.note = std::to_string(file.hits.size());
    out.strong = true;
    out.indent = kFile;
    Element line = look::row(*ui, out);
    line.child(chevron(file.open, kChevron));
    look::tip(*ui, line, platform::shown(file.path));
    return line;
}

Element SearchView::State::hit_row(const Results::Row& row) {
    const FileHits& file = answer.results.files()[row.file];
    const Hit& hit = file.hits[*row.hit];
    look::Row out = row_for(row);
    out.indent = kLine;
    Element line = look::row(*ui, out);
    line.child(line_of(hit, out.chosen, row_width()));
    look::tip(*ui, line, "Line " + std::to_string(hit.range.start.line + 1) + ": " + hit.line);
    return line;
}

// What a row has for words, between its icon and its end.
float SearchView::State::row_width() const { return (list.box().w > 0 ? list.box().w : 230) - kFile - 9; }

// The line with its match, and with what the match becomes.
Element SearchView::State::line_of(const Hit& whole, bool strong, float room) {
    const look::Tokens& t = look::tokens();
    const std::string becomes = replaces ? in_one_line(replaced(whole, answer.question.wanted, replacement)) : std::string();
    const Hit hit = fitted(whole, static_cast<std::size_t>(std::max(room / kLetter, 8.0f)), letters_in(becomes));
    const bamboo::Color around = strong ? t.text : t.soft;
    std::vector<TextRun> runs;
    if (hit.from > 0) runs.push_back({.text = hit.line.substr(0, hit.from), .color = around});
    TextRun match{.text = hit.line.substr(hit.from, hit.to - hit.from), .background = t.found, .background_radius = 3, .color = t.text};
    if (replaces) {
        match.strikethrough = true;
        match.background = t.removed_word;
    }
    runs.push_back(std::move(match));
    if (!becomes.empty()) runs.push_back({.text = becomes, .background = t.added_word, .background_radius = 3, .color = t.text});
    if (hit.to < hit.line.size()) runs.push_back({.text = hit.line.substr(hit.to), .color = around});
    std::string words;
    for (TextRun& one : runs) words += one.text = text::all_seen(one.text);
    return look::label(words, around).text_runs(std::move(runs)).grow().min_w(px(0));
}

Element SearchView::State::replace_button(const Results::Row& row) {
    look::Button button;
    button.icon = "ArrowSwap";
    button.small = true;
    button.raised = true;
    button.tip = row.hit ? "Replace this one (Ctrl Enter)" : "Replace all in this file (Ctrl Enter)";
    button.click = with_row(row, &State::replace);
    return look::button(*ui, button);
}

// The button for one row shows only where the pointer is: on every row it would
// be a column of noise.
void SearchView::State::watch_pointer(Element& out, std::size_t number) {
    const std::weak_ptr<State> weak = weak_from_this();
    out.on_hover_move([weak, number](float, float) {
        const auto state = weak.lock();
        if (!state || state->pointed == number) return;
        state->pointed = number;
        platform::repaint();
    });
}

void SearchView::State::click(const Results::Row& row) {
    chosen = row;
    by_keyboard = false;
    // First the list, then the window decides whether the text gets the keyboard.
    ui->request_focus(key);
    platform::repaint();
    const FileHits& file = answer.results.files()[row.file];
    if (!row.hit) return open_or_close(row.file, !file.open);
    if (hooks.open) hooks.open(file.path, file.hits[*row.hit].range);
}

} // namespace guoi::project
