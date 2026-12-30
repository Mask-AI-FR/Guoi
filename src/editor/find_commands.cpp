#include "editor/find_commands.hpp"

#include "editor/pane.hpp"
#include "editor/same_words.hpp"
#include "editor/words.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <optional>
#include <string_view>

namespace guoi::editor {

namespace {

constexpr std::size_t kAtOnce = 256 * 1024; // bytes that are replaced while the user waits

// Every sign means itself again.
std::string as_pattern(std::string_view words) {
    std::string out;
    for (const char c : words) {
        if (std::string_view("\\^$.|?*+()[]{}").find(c) != std::string_view::npos) out += '\\';
        out += c;
    }
    return out;
}

void look_for_words(Pane& pane, const std::string& words) {
    text::SearchFor wanted = pane.finding.wanted();
    wanted.words = wanted.pattern ? as_pattern(words) : words;
    pane.finding.look_for(std::move(wanted));
}

// Selected words, or the word at the caret, which is selected then: it is the
// place to go on from.
std::string words_at_cursor(Pane& pane) {
    if (const std::optional<Wanted> selected = selected_words(pane)) return selected->words;
    const text::Position caret = pane.caret();
    const std::string& line = pane.layout.line(caret.line).bytes();
    const WordRange word = word_at(line, caret.column);
    std::string words = line.substr(static_cast<std::size_t>(word.from), static_cast<std::size_t>(word.to - word.from));
    if (words.find_first_not_of(" \t") == std::string::npos) return {};
    const std::size_t start = pane.text().line_start(caret.line);
    pane.act([&] { pane.document.set_cursors({{start + static_cast<std::size_t>(word.from), start + static_cast<std::size_t>(word.to)}}); });
    return words;
}

void select_place(Pane& pane, const Found& place) {
    pane.find_bar.shown = {place.from, place.to};
    pane.act([&] {
        pane.run.stop();
        pane.document.set_cursors({pane.find_bar.shown});
    }, Screen::Reveal::middle);
    // Also when it was selected already: the text may be scrolled away.
    pane.screen.reveal(pane.caret(), Screen::Reveal::middle);
    platform::repaint();
}

// The first one that starts at `from` or later, else the first one of all.
const Found* first_place(const std::vector<Found>& places, std::size_t from) {
    if (places.empty()) return nullptr;
    const auto found = std::partition_point(places.begin(), places.end(), [from](const Found& one) { return one.from < from; });
    return found == places.end() ? &places.front() : &*found;
}

const Found& next_to(const std::vector<Found>& places, std::optional<std::size_t> here, const Cursor& cursor, bool back) {
    if (here) return places[(*here + (back ? places.size() - 1 : 1)) % places.size()];
    if (!back) return *first_place(places, cursor.to());
    const auto found = std::partition_point(places.begin(), places.end(), [&](const Found& one) { return one.to <= cursor.from(); });
    return found == places.begin() ? places.back() : *(found - 1);
}

void step(Pane& pane, bool back) {
    const std::vector<Found>& places = pane.finding.places().list;
    if (places.empty()) {
        // With the bar open its count says so already.
        if (!pane.find_bar.open) look::say("\"" + pane.finding.wanted().words + "\" is not in this file");
        return;
    }
    const Cursor cursor = pane.main_cursor();
    const Found place = next_to(places, pane.finding.at(cursor), cursor, back);
    pane.find_bar.start = place.from;
    select_place(pane, place);
}

void show_first(Pane& pane) {
    if (const Found* const place = first_place(pane.finding.places().list, pane.find_bar.start)) return select_place(pane, *place);
    // Nothing: back to where it began, so that wrong words lose nobody's place.
    pane.find_bar.shown = {pane.find_bar.start, pane.find_bar.start};
    pane.act([&] { pane.document.set_cursors({pane.find_bar.shown}); }, Screen::Reveal::none);
}

void take_replaced(Pane& pane, const Replaced& done) {
    if (!done.trouble.empty()) return look::say(done.trouble, true);
    if (done.count == 0) return;
    // Typed in the meantime: these places are not right any more.
    if (!done.text.before.same_copy(pane.text())) return replace_all(pane);
    pane.find_bar.note = with_commas(done.count) + " replaced";
    if (done.more) look::say("There are more places than can be replaced at once. Do it again for the rest");
    pane.act([&] {
        pane.run.stop();
        pane.document.apply(done.text);
    }, Screen::Reveal::none);
}

} // namespace

std::string find_key(const Pane& pane) { return pane.frame_key + "/find"; }
std::string replace_key(const Pane& pane) { return pane.frame_key + "/replace"; }

std::string with_commas(std::size_t number) {
    std::string out = std::to_string(number);
    for (int at = static_cast<int>(out.size()) - 3; at > 0; at -= 3) out.insert(static_cast<std::size_t>(at), ",");
    return out;
}

void write_in_bar(Pane& pane, bool replacing) {
    if (!pane.ui) return;
    const std::string& text = replacing ? pane.find_bar.with : pane.finding.wanted().words;
    look::fill_field(*pane.ui, replacing ? replace_key(pane) : find_key(pane), text, 0, text.size());
}

void open_find(Pane& pane, bool replaces) {
    const std::optional<Wanted> selected = selected_words(pane);
    if (selected) look_for_words(pane, selected->words);
    FindBar& bar = pane.find_bar;
    bar.open = true;
    bar.replaces = bar.replaces || replaces;
    bar.note.clear();
    bar.start = pane.main_cursor().from();
    bar.shown = pane.main_cursor();
    write_in_bar(pane, replaces && !pane.finding.wanted().words.empty());
    platform::repaint();
}

void close_find(Pane& pane) {
    if (!pane.find_bar.open) return;
    pane.find_bar.open = false;
    pane.find_bar.replaces = false;
    pane.take_keyboard();
}

void show_replacing(Pane& pane, bool replaces) {
    pane.find_bar.replaces = replaces;
    write_in_bar(pane, replaces);
    platform::repaint();
}

void look_for(Pane& pane, text::SearchFor wanted) {
    FindBar& bar = pane.find_bar;
    bar.note.clear();
    // The user has clicked somewhere else in the meantime: from there now.
    if (!same_places({bar.shown}, {pane.main_cursor()})) bar.start = pane.main_cursor().from();
    pane.finding.look_for(std::move(wanted));
    pane.finding.when_ready(pane, show_first);
    platform::repaint();
}

void go_to_place(Pane& pane, bool back) {
    if (pane.finding.wanted().words.empty()) {
        const std::string words = words_at_cursor(pane);
        if (words.empty()) return open_find(pane, false);
        look_for_words(pane, words);
    }
    pane.find_bar.note.clear();
    pane.finding.when_ready(pane, [back](Pane& at) { step(at, back); });
}

void replace_here(Pane& pane) {
    pane.find_bar.note.clear();
    pane.finding.when_ready(pane, [](Pane& at) {
        const std::optional<std::size_t> here = at.finding.at(at.main_cursor());
        if (!here) return step(at, false);
        const Found place = at.finding.places().list[*here];
        const auto with = replacement_at(at.text(), at.finding.wanted(), at.find_bar.with, place);
        if (!with) return; // it is no such place any more; the next search says where they are
        const std::size_t end = place.from + with->size();
        at.act([&] {
            at.run.stop();
            at.change({{place.from, place.to - place.from, *with}}, {{end, end}});
        });
        at.finding.when_ready(at, [end, nothing = place.from == place.to](Pane& now) {
            // A pattern such as "$" is at this very place again: not twice.
            const Found* const next = first_place(now.finding.places().list, nothing ? end + 1 : end);
            if (next) select_place(now, *next);
        });
    });
}

void replace_all(Pane& pane) {
    if (pane.finding.wanted().words.empty()) return;
    const bool quick = !pane.finding.wanted().pattern && pane.text().size() <= kAtOnce;
    if (quick) return take_replaced(pane, replaced_all(pane.text(), pane.finding.wanted(), pane.find_bar.with));
    platform::in_background([text = pane.text(), wanted = pane.finding.wanted(), with = pane.find_bar.with] { return replaced_all(text, wanted, with); },
                            pane.callback([](Pane& at, const Replaced& done) { take_replaced(at, done); }));
}

} // namespace guoi::editor
