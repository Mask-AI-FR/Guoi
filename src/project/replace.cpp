#include "project/replace.hpp"

#include "platform/files.hpp"
#include "project/contents.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string_view>

namespace guoi::project {

namespace {

constexpr const char* kChanged = "It changed after the search";

struct Found {
    std::size_t start = 0; // bytes
    std::size_t end = 0;
    text::Range range;
    std::string becomes;
    std::size_t line = 0; // number_of() it
};

struct Again {
    std::vector<Found> chosen;
    std::vector<std::size_t> others; // where the other matches of the list start, in bytes
    bool too_hard = false;           // for the pattern: nobody knows all of them
};

text::Position start_of(const text::Range& range) { return range.start; }
text::Position start_of_place(const ReplaceOrder::Place& place) { return place.range.start; }

Again find_again(const ReplaceOrder& order, const text::SearchFor& wanted, const std::string& replacement, std::string_view text) {
    Again out;
    text::Position last = order.places.empty() ? text::Position{} : order.places.back().range.start;
    if (!order.others.empty()) last = std::max(last, order.others.back().start);
    text::Matcher matcher(wanted);
    HitMaker maker(text, false);
    const text::Matcher::End end = matcher.each(text, [&](const text::Match& match) {
        if (match.start == match.end) return true;
        const Hit hit = maker.make(match);
        const text::Range& range = hit.range;
        if (std::ranges::binary_search(order.places, range.start, {}, start_of_place)) {
            std::string becomes = wanted.pattern ? text::fill_in(replacement, match.groups) : replacement;
            out.chosen.push_back({match.start, match.end, range, std::move(becomes), number_of(hit.line)});
        } else if (std::ranges::binary_search(order.others, range.start, {}, start_of)) {
            out.others.push_back(match.start);
        }
        return range.start < last;
    });
    out.too_hard = end == text::Matcher::End::too_hard;
    return out;
}

// Fails closed: what is written has to be what the list showed, or nothing is.
// The line counts too: a file with two names is in the list twice, and "tea",
// already "teapot" under the first name, would become "teapotpot".
bool as_it_was_shown(const ReplaceOrder& order, const Again& now) {
    return std::ranges::equal(now.chosen, order.places, [](const Found& found, const ReplaceOrder::Place& place) {
        return found.range == place.range && found.becomes == place.becomes && found.line == place.line;
    });
}

std::string with(const std::vector<Found>& chosen, std::string_view text) {
    std::string out;
    std::size_t done = 0;
    for (const Found& one : chosen) {
        out += text.substr(done, one.start - done);
        out += one.becomes;
        done = one.end;
    }
    return out += text.substr(done);
}

// The other matches of the list in the new text. A search for all would also find
// what stands in the new words, and "tea" in "green tea" could be replaced for ever.
std::vector<Hit> others_in(std::string_view text, const Again& before, const text::SearchFor& wanted) {
    std::vector<std::size_t> starts;
    auto next = before.chosen.begin();
    std::ptrdiff_t moved = 0;
    for (const std::size_t start : before.others) {
        for (; next != before.chosen.end() && next->start < start; ++next) {
            moved += static_cast<std::ptrdiff_t>(next->becomes.size()) - static_cast<std::ptrdiff_t>(next->end - next->start);
        }
        starts.push_back(static_cast<std::size_t>(static_cast<std::ptrdiff_t>(start) + moved));
    }
    std::vector<Hit> out;
    if (starts.empty()) return out;
    text::Matcher matcher(wanted);
    HitMaker maker(text, wanted.pattern);
    static_cast<void>(matcher.each(text, [&](const text::Match& match) {
        if (match.start != match.end && std::ranges::binary_search(starts, match.start)) out.push_back(maker.make(match));
        return match.start < starts.back();
    }));
    return out;
}

} // namespace

std::string replaced(const Hit& hit, const text::SearchFor& wanted, const std::string& replacement) {
    if (!wanted.pattern) return replacement;
    return text::fill_in(replacement, std::vector<std::string_view>(hit.groups.begin(), hit.groups.end()));
}

ReplacePlan plan_replace(const ReplaceOrder& order, const text::SearchFor& wanted, const std::string& replacement) {
    ReplacePlan out;
    out.path = order.path;
    out.stamp = platform::stamp(order.path);
    Contents contents;
    if (order.open) contents.text = order.open->str();
    else contents = read_contents(order.path);
    if (!order.open && contents.kind != Contents::Kind::text) {
        out.trouble = contents.trouble.empty() ? kChanged : contents.trouble;
        return out;
    }
    const Again now = find_again(order, wanted, replacement, contents.text);
    if (now.too_hard || !as_it_was_shown(order, now)) {
        out.trouble = now.too_hard ? "This pattern takes too long in it" : kChanged;
        return out;
    }
    const std::string text = with(now.chosen, contents.text);
    for (const Found& one : now.chosen) out.edits.emplace_back(one.range, one.becomes);
    out.left = others_in(text, now, wanted);
    out.own = {number_of(text), std::make_shared<const std::vector<Hit>>(out.left)};
    if (order.open) return out;
    int lost = 0;
    out.bytes = text::to_bytes(text::Text(text), contents.format, &lost);
    // Fails closed: a sign that turns into "?" is lost for good.
    if (lost > 0) out.trouble = "Its encoding, " + std::string(text::name_of(contents.format.encoding)) + ", cannot hold the new words";
    return out;
}

platform::Result<platform::Done> write_plan(const ReplacePlan& plan) {
    const platform::Result<std::uint64_t> written = platform::replace_file(plan.path, plan.bytes, plan.stamp);
    if (written && *written != 0) return platform::Done{};
    return platform::Result<platform::Done>::failed(written ? kChanged : written.reason());
}

} // namespace guoi::project
