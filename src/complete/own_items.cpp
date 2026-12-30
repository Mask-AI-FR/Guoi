#include "complete/own_items.hpp"

#include "complete/snippet_text.hpp"
#include "complete/snippets.hpp"

#include <algorithm>
#include <filesystem>

namespace guoi::complete {

namespace {

constexpr std::size_t kMostWords = 60;

Candidate made(Item item, Trust trust, const std::string& typed) {
    Candidate out;
    out.letters = letters_of(item.label);
    out.item = std::move(item);
    out.trust = trust;
    out.typed = typed;
    return out;
}

void add_words(std::vector<Candidate>& out, const Spot& spot, const Nearby& nearby) {
    const auto add = [&](const std::string& word, std::string about) {
        Item item;
        item.label = word;
        item.about = std::move(about);
        item.kind = ItemKind::word;
        out.push_back(made(std::move(item), Trust::word, spot.word));
    };
    for (const auto& [word, away] : nearby) {
        if (fit(spot.word, word) > 0) add(word, "Word in this file");
    }
    for (const FoundWord& word : find_words(spot.word, spot.path, kMostWords)) {
        if (nearby.contains(word.text)) continue;
        add(word.text, word.path == spot.path ? "Word in this file" : "Word in " + std::filesystem::path(word.path).filename().string());
    }
}

void add_keywords(std::vector<Candidate>& out, const Spot& spot) {
    for (const std::string& keyword : spot.language->keywords) {
        if (fit(spot.word, keyword) == 0) continue;
        Item item;
        item.label = keyword;
        item.about = "Word of " + spot.language->name; // names such as abs are among them, not only keywords
        item.kind = ItemKind::keyword;
        out.push_back(made(std::move(item), Trust::keyword, spot.word));
    }
}

void add_snippets(std::vector<Candidate>& out, const Spot& spot) {
    const SnippetWorld world{std::filesystem::path(spot.path).filename().string(), {}};
    for (const Snippet& snippet : snippets_for(*spot.language)) {
        if ((!snippet.anywhere && !spot.line_start) || fit(spot.word, snippet.word) == 0) continue;
        Item item;
        item.label = snippet.word;
        item.detail = "snippet";
        item.about = snippet.title;
        item.insert = simple_snippet(snippet.body, world);
        item.snippet = true;
        item.kind = ItemKind::snippet;
        out.push_back(made(std::move(item), Trust::keyword, spot.word));
    }
}

} // namespace

Spot spot_at(const text::Text& text, text::Position word_begin, const syntax::Language& language) {
    Spot out;
    out.language = &language;
    const std::string line = text.line(word_begin.line);
    const std::string_view before = std::string_view(line).substr(0, static_cast<std::size_t>(word_begin.column));
    out.member = before.ends_with('.') || before.ends_with("->") || before.ends_with("::");
    // ".." is a range or a path, not a thing with members.
    if (before.ends_with("..")) out.member = false;
    out.line_start = std::all_of(before.begin(), before.end(), [](char c) { return c == ' ' || c == '\t'; });
    return out;
}

std::vector<Candidate> own_items(const Spot& spot, const Nearby& nearby, bool known_members) {
    std::vector<Candidate> out;
    if (spot.word.empty() && !spot.line_start) return out; // everything would be noise
    if (!spot.member || !known_members) {
        if (!spot.word.empty()) add_words(out, spot, nearby);
    }
    if (spot.member) return out;
    add_keywords(out, spot);
    add_snippets(out, spot);
    return out;
}

} // namespace guoi::complete
