#include "terminal/actions.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "terminal/link_actions.hpp"

#include <bamboo/core/primary_selection.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace guoi::terminal {

namespace {

constexpr std::size_t kShownLines = 4;
constexpr std::size_t kShownLetters = 60;

bool runs_full_screen(const Pane& pane) { return Session::Turn(*pane.session)->full_screen(); }

void send(Pane& pane, const std::string& text) {
    if (!pane.running()) return;
    pane.selection.clear();
    pane.to_the_end();
    pane.wants_focus = true; // the middle button also pastes where the keyboard is not yet
    Session::Turn(*pane.session)->paste(text);
    platform::repaint();
}

// The first lines, so that somebody sees what they are about to run.
std::string preview(const std::string& text, std::ptrdiff_t lines) {
    std::string out;
    std::size_t from = 0;
    for (std::size_t i = 0; i < kShownLines && from < text.size(); ++i) {
        const std::size_t end = std::min(text.find('\r', from), text.size());
        std::size_t length = std::min(end - from, kShownLetters);
        while (length > 0 && from + length < text.size() && (static_cast<unsigned char>(text[from + length]) & 0xC0) == 0x80) --length;
        out += (i ? "\n" : "") + text.substr(from, length) + (length < end - from ? "..." : "");
        from = end + 1;
    }
    const auto rest = static_cast<std::size_t>(lines) > kShownLines ? static_cast<std::size_t>(lines) - kShownLines : 0;
    return rest > 0 ? out + "\nand " + std::to_string(rest) + (rest == 1 ? " more line" : " more lines") : out;
}

void ask_before_paste(Pane& pane, const std::string& text, std::ptrdiff_t lines) {
    look::Question question;
    question.title = "Paste " + std::to_string(lines) + " lines?";
    question.body = "The terminal may run each line at once.\n\n" + preview(text, lines);
    question.answers = {{.words = "Paste", .main = true, .click = pane.callback([text](Pane& own) { send(own, text); })},
                        {.words = "Cancel", .click = pane.callback([](Pane& own) { own.wants_focus = true; })}};
    look::ask(std::move(question));
}

std::string selected_words(const Pane& pane) {
    if (!pane.session || pane.selection.empty()) return {};
    const Session::Turn screen(*pane.session);
    return words_in(*screen, pane.selection.range());
}

void paste_words(Pane& pane, const std::string& words) {
    std::string text = as_typed(words);
    if (text.empty()) return;
    if (runs_full_screen(pane)) return send(pane, text); // an editor takes it as text
    // A line break at the end would run the line before anybody has read it.
    text.erase(text.find_last_not_of('\r') + 1);
    const auto lines = std::count(text.begin(), text.end(), '\r') + 1;
    if (lines > 1) ask_before_paste(pane, text, lines);
    else send(pane, text);
}

} // namespace

void copy(Pane& pane) {
    const std::string words = selected_words(pane);
    if (!words.empty() && pane.ui) pane.ui->set_clipboard_text(words);
}

void paste(Pane& pane) {
    if (pane.running() && pane.ui) paste_words(pane, pane.ui->get_clipboard_text());
}

void offer_selection(Pane& pane) {
    const std::string words = selected_words(pane);
    if (!words.empty()) bamboo::set_primary_selection(words);
}

void paste_selection(Pane& pane) {
    if (pane.running()) paste_words(pane, bamboo::primary_selection());
}

void select_all(Pane& pane) {
    if (!pane.session) return;
    {
        const Session::Turn screen(*pane.session);
        std::int64_t last = screen->end_row() - 1;
        while (last > screen->first_row() && screen->row(last).cells.empty()) --last;
        const std::int64_t first = screen->full_screen() ? screen->screen_row() : screen->first_row();
        pane.selection.select(*screen, {{first, 0}, {last, screen->size().columns}});
    }
    platform::repaint();
}

void clear(Pane& pane) {
    if (!pane.session) return;
    pane.selection.clear();
    pane.top.reset();
    Session::Turn(*pane.session)->clear();
    platform::repaint();
}

void open_menu_at(Pane& pane, float x, float y) {
    if (!pane.session) return;
    const float left = pane.area.x + x;
    const float top = pane.area.y + y;
    pane.wants_focus = true;
    with_link_at(pane, x, y, pane.callback([left, top](Pane& own, const LinkState& link) {
        std::vector<look::MenuItem> items;
        if (link.works()) {
            const std::string words = link.path.empty() ? "Open this address" : "Open " + link.found->link.file;
            items.push_back({.words = words, .shortcut = "Ctrl click", .icon = "Open", .run = own.callback([link](Pane& later) { open_link(later, link); })});
            items.push_back({});
        }
        items.push_back({.words = "Copy", .shortcut = "Ctrl Shift C", .icon = "Copy", .enabled = !own.selection.empty(), .run = own.callback([](Pane& later) { copy(later); })});
        items.push_back({.words = "Paste", .shortcut = "Ctrl Shift V", .icon = "ClipboardPaste", .enabled = own.running(), .run = own.callback([](Pane& later) { paste(later); })});
        items.push_back({.words = "Select everything", .shortcut = "Ctrl Shift A", .run = own.callback([](Pane& later) { select_all(later); })});
        items.push_back({});
        items.push_back({.words = "Clear", .shortcut = "Ctrl Shift K", .icon = "Broom", .run = own.callback([](Pane& later) { clear(later); })});
        look::open_menu(left, top, std::move(items));
    }));
}

} // namespace guoi::terminal
