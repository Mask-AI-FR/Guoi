#include "complete/ranking.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_map>

namespace guoi::complete {

namespace {

constexpr int kDeprecated = 8; // points an outdated name loses

// Steps, not lines: whether a name is used 4 or 6 lines away says nothing.
int step_of(int lines) {
    if (lines <= 3) return 0;
    if (lines <= 15) return 1;
    return lines <= 60 ? 2 : 3;
}

constexpr int kNotNear = 4;
constexpr int kOnlyAWord = 5; // more than any of the steps

bool is_own_snippet(const Candidate& candidate) { return candidate.item.snippet && candidate.trust != Trust::server; }

const std::string& order_of(const Item& item) { return item.order.empty() ? item.label : item.order; }

bool before_in_alphabet(const std::string& one, const std::string& two) {
    const auto small = [](char c) { return std::tolower(static_cast<unsigned char>(c)); };
    const auto [a, b] = std::mismatch(one.begin(), one.end(), two.begin(), two.end(), [&small](char x, char y) { return small(x) == small(y); });
    if (a == one.end() && b == two.end()) return one < two;
    return a == one.end() || (b != two.end() && small(*a) < small(*b));
}

// `typed`: there are letters of the word already. More branches than usual, on
// purpose: one line for each rule, and their order from top to bottom is what
// this function says.
bool better(const Row& a, const Row& b, bool typed) {
    const Item& one = a.candidate->item;
    const Item& two = b.candidate->item;
    if (a.fit != b.fit) return a.fit > b.fit;
    // "for" typed to its end: the keyword is there already, the loop is not.
    if (typed && a.candidate->typed == one.label && is_own_snippet(*a.candidate) != is_own_snippet(*b.candidate)) return is_own_snippet(*a.candidate);
    if (one.preferred != two.preferred) return one.preferred;
    // With nothing typed yet, one reads the list: then its own order is calmer.
    if (typed && a.away != b.away) return a.away < b.away;
    if (a.candidate->trust != b.candidate->trust) return a.candidate->trust > b.candidate->trust;
    if (const int order = order_of(one).compare(order_of(two)); order != 0) return order < 0;
    if (typed && one.label.size() != two.label.size()) return one.label.size() < two.label.size();
    if (one.label != two.label) return before_in_alphabet(one.label, two.label);
    // One name from several modules: people write the short way, "next/link" and
    // not "next/dist/client/link".
    if (one.detail.size() != two.detail.size()) return one.detail.size() < two.detail.size();
    return one.detail < two.detail;
}

// The one word an item stands for: "append(…)" is "append", "order.total" is
// none, and "if (…) {…}" is more than the word "if".
std::string_view word_of(const Item& item) {
    if (item.kind == ItemKind::keyword || item.kind == ItemKind::snippet) return {};
    const std::string_view name = name_of(item.label);
    constexpr std::string_view kMayFollow = "(<!";
    return name.size() == item.label.size() || kMayFollow.find(item.label[name.size()]) != std::string_view::npos ? name : std::string_view();
}

// The same word from two sources: the one that knows more about it stays. Two
// from the same source are two things, such as one name to import from two
// modules, and so are a keyword and the snippet of the same name.
void drop_twins(std::vector<Row>& rows) {
    std::unordered_map<std::string_view, Trust> best;
    const auto note = [&best](std::string_view word, Trust trust) {
        const auto [known, first] = best.emplace(word, trust);
        if (!first) known->second = std::max(known->second, trust);
    };
    for (const Row& row : rows) {
        if (is_own_snippet(*row.candidate)) continue;
        note(text_of(row.candidate->item), row.candidate->trust);
        if (const std::string_view word = word_of(row.candidate->item); !word.empty()) note(word, row.candidate->trust);
    }
    std::erase_if(rows, [&best](const Row& row) {
        return !is_own_snippet(*row.candidate) && best[text_of(row.candidate->item)] != row.candidate->trust;
    });
}

} // namespace

const std::string& text_of(const Item& item) { return item.insert.empty() ? item.label : item.insert; }

std::string_view name_of(std::string_view label) {
    std::size_t end = 0;
    while (end < label.size() && in_name(label[end], "-")) ++end;
    return end == 0 ? label : label.substr(0, end);
}

bool is_whole(const Candidate& candidate) {
    return !candidate.item.snippet && candidate.item.also.empty() && !candidate.typed.empty() && text_of(candidate.item) == candidate.typed;
}

Compared compared(const Candidate& candidate) {
    const Item& item = candidate.item;
    Compared out{candidate.typed, item.filter.empty() ? item.label : item.filter};
    const std::string_view lead = out.typed.substr(0, candidate.lead);
    if (!out.text.starts_with(lead)) return out;
    out.typed.remove_prefix(lead.size());
    out.text.remove_prefix(lead.size());
    return out;
}

void add_fitting(std::vector<Row>& rows, std::vector<Candidate>& candidates, const Nearby& nearby) {
    std::string_view typed;
    std::uint64_t needed = 0;
    for (Candidate& candidate : candidates) {
        if (candidate.typed != typed) {
            typed = candidate.typed;
            needed = letters_of(typed);
        }
        if ((needed & ~candidate.letters) != 0) continue;
        const Item& item = candidate.item;
        const Compared both = compared(candidate);
        Row row{&candidate, fit(both.typed, both.text), kNotNear};
        if (row.fit == 0) continue;
        if (item.outdated) row.fit = std::max(1, row.fit - kDeprecated);
        // Not the "std" of "std::total_order": that one is close by everywhere.
        if (const auto near = nearby.find(name_of(both.text)); near != nearby.end()) row.away = step_of(near->second);
        rows.push_back(row);
    }
}

void put_away_inner_names(std::vector<Row>& rows) {
    const auto is_inner = [](const Row& row) {
        const std::string_view name = name_of(row.candidate->item.label);
        return name.size() > 4 && name.starts_with("__") && name.ends_with("__");
    };
    if (!std::all_of(rows.begin(), rows.end(), is_inner)) std::erase_if(rows, is_inner);
}

void doubt_words(std::vector<Row>& rows) {
    for (Row& row : rows) {
        if (row.candidate->trust == Trust::word) row.away += kOnlyAWord;
    }
}

void put_in_order(std::vector<Row>& rows, std::size_t most) {
    drop_twins(rows);
    const bool typed = std::any_of(rows.begin(), rows.end(), [](const Row& row) { return row.candidate->typed.size() > row.candidate->lead; });
    const auto end = rows.begin() + static_cast<std::ptrdiff_t>(std::min(most, rows.size()));
    std::partial_sort(rows.begin(), end, rows.end(), [typed](const Row& a, const Row& b) { return better(a, b, typed); });
    rows.erase(end, rows.end());
}

int find_row(const std::vector<Row>& rows, const Item& item) {
    const std::string_view text = text_of(item);
    const auto writes_it = [text](const Row& row) { return text_of(row.candidate->item) == text; };
    // The same name from another module would bring another import.
    auto found = std::find_if(rows.begin(), rows.end(), [&](const Row& row) { return writes_it(row) && row.candidate->item.detail == item.detail; });
    if (found == rows.end()) found = std::find_if(rows.begin(), rows.end(), writes_it);
    if (found == rows.end()) found = std::find_if(rows.begin(), rows.end(), [text](const Row& row) { return word_of(row.candidate->item) == text; });
    return found == rows.end() ? -1 : static_cast<int>(found - rows.begin());
}

int hold_in_place(std::vector<Row>& rows, const Item& item, int index) {
    const int found = find_row(rows, item);
    if (found < 0) return 0;
    const Row kept = rows[static_cast<std::size_t>(found)];
    rows.erase(rows.begin() + found);
    index = std::clamp(index, 0, static_cast<int>(rows.size()));
    rows.insert(rows.begin() + index, kept);
    return index;
}

} // namespace guoi::complete
