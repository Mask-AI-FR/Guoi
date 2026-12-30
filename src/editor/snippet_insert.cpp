#include "editor/snippet_insert.hpp"

#include "editor/indent.hpp"
#include "editor/pairs.hpp"
#include "editor/places.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

// More carets than anybody fills places with; following them all would cost
// more than a key press may.
constexpr std::size_t kMostCarets = 200;

struct Target {
    std::size_t at = 0;
    std::size_t end = 0;
};

struct Filled {
    std::vector<text::Edit> edits;
    std::vector<SnippetPlace> places;  // of the whole text, after the edits
    std::vector<Cursor> ends;          // behind each piece that was put in
    std::vector<std::size_t> closings; // the brackets and quotes right behind a place
};

// Part of a word was typed at every cursor, so the same goes away at each. Where
// other text stands, nothing does.
std::vector<Target> targets(const Pane& pane, std::size_t from, std::size_t to) {
    const text::Text& text = pane.text();
    const std::size_t head = pane.main_cursor().head;
    const std::string before = from < head ? text.slice(from, head) : "";
    const std::string after = head < to ? text.slice(head, to) : "";
    std::vector<Target> out;
    std::size_t used = 0;
    for (const Cursor& cursor : pane.document.cursors()) {
        Target target{cursor.from(), cursor.to()};
        if (&cursor == &pane.main_cursor()) target = {from, to};
        else {
            if (target.at >= before.size() && text.slice(target.at - before.size(), target.at) == before) target.at -= before.size();
            if (text.slice(target.end, target.end + after.size()) == after) target.end += after.size();
        }
        target.at = std::max(target.at, used);
        target.end = std::max(target.end, target.at);
        used = target.end;
        out.push_back(target);
    }
    return out;
}

bool over_each_other(const text::Edit& edit, const Target& target) {
    const std::size_t end = edit.at + edit.removed;
    if (edit.removed == 0 || target.at == target.end) return edit.at > target.at && edit.at < target.end;
    return edit.at < target.end && target.at < end;
}

std::vector<text::Edit> other_edits(const Pane& pane, const OtherEdits& also, const std::vector<Target>& used) {
    std::vector<text::Edit> out;
    for (const auto& [range, words] : also) {
        const std::size_t a = pane.text().offset(range.start);
        const std::size_t b = pane.text().offset(range.end);
        text::Edit edit{std::min(a, b), std::max(a, b) - std::min(a, b), words};
        if (std::none_of(used.begin(), used.end(), [&](const Target& target) { return over_each_other(edit, target); })) out.push_back(std::move(edit));
    }
    return out;
}

// After the arguments of "price(count)" people type the bracket too, as if they
// had written it all.
std::vector<std::size_t> closings_behind(const Snippet& snippet, std::size_t start) {
    std::vector<std::size_t> out;
    for (const SnippetPlace& place : snippet.places) {
        for (std::size_t at = place.to; at < snippet.text.size(); ++at) {
            if (opening_of(snippet.text[at]) == '\0' && !is_quote(snippet.text[at])) break;
            out.push_back(start + at);
        }
    }
    return out;
}

Filled fill(const Pane& pane, const std::vector<Target>& all, std::string_view written, std::vector<text::Edit> others) {
    const std::string step = indent_step(pane.options);
    std::vector<Snippet> snippets;
    Filled out;
    out.edits = std::move(others); // first, so that they come before a snippet at the same place
    for (const Target& target : all) {
        const text::Position place = pane.text().position(target.at);
        const std::string line = pane.text().line(place.line).substr(0, static_cast<std::size_t>(place.column));
        snippets.push_back(read_snippet(written, indent_of(line), step));
        out.edits.push_back({target.at, target.end - target.at, snippets.back().text});
    }
    out.edits = in_order(std::move(out.edits), pane.text().size());
    const Moves moves(out.edits);
    for (std::size_t i = 0; i < all.size(); ++i) {
        const bool replaces = all[i].end > all[i].at;
        const std::size_t end = moves(all[i].end, replaces ? Stick::before : Stick::behind);
        const std::size_t start = end - std::min(end, snippets[i].text.size());
        for (const SnippetPlace& place : snippets[i].places) out.places.push_back({place.number, start + place.from, start + place.to});
        for (const std::size_t closing : closings_behind(snippets[i], start)) out.closings.push_back(closing);
        out.ends.push_back({end, end});
    }
    return out;
}

} // namespace

void insert_snippet(Pane& pane, text::Range replaced, std::string_view written, const OtherEdits& also) {
    const std::size_t a = pane.text().offset(replaced.start);
    const std::size_t b = pane.text().offset(replaced.end);
    const std::vector<Target> all = targets(pane, std::min(a, b), std::max(a, b));
    Filled filled = fill(pane, all, written, other_edits(pane, also, all));
    pane.act([&] {
        SnippetRun places;
        places.start(filled.places);
        const std::vector<Cursor> carets = places.active() ? places.here() : filled.ends;
        const bool to_visit = std::any_of(filled.places.begin(), filled.places.end(), [](const SnippetPlace& place) { return place.number != 0; });
        pane.change(std::move(filled.edits), carets);
        pane.closers.add(filled.closings);
        // Without places of its own it is just text, also inside another snippet.
        if (to_visit && carets.size() <= kMostCarets) pane.snippet = std::move(places);
    });
}

bool visit_place(Pane& pane, bool back) {
    if (!pane.snippet.active()) return false;
    std::vector<Cursor> carets = pane.snippet.step(back);
    if (carets.empty()) return true; // Shift+Tab at the first place stays there
    pane.act([&] {
        pane.run.stop();
        pane.document.set_cursors(std::move(carets));
    });
    return true;
}

} // namespace guoi::editor
