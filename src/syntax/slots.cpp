#include "syntax/slots.hpp"

#include "syntax/directives.hpp"
#include "syntax/scanner.hpp"
#include "syntax/tree.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>

namespace guoi::syntax {

namespace {

// Signs that never close are something else. The search for the other end stops
// here, or one of them would send it through the whole file.
constexpr std::size_t kLongestSlot = 4000;

struct Signs {
    std::string_view open;
    std::string_view close;
    std::string_view more_open;  // can follow the opening signs: "{{-", "<%="
    std::string_view more_close; // and stand in front of the closing ones
};

constexpr auto kSigns = std::to_array<Signs>({
    {"{{", "}}", "{-~#/^>&", "-~"},
    {"{%", "%}", "-+~", "-+~"},
    {"<%", "%>", "-_=@!%", "-_"},
    {"{!!", "!!}", "", ""},
});

// What a comment holds is not looked at: often it shows how to write a slot.
struct Comment {
    std::string_view open;
    std::string_view end; // of the comment itself, when it has one of its own
    std::string_view close;
};

// Of Handlebars, Go, Blade, Jinja, Java, Ruby and Razor. The longer signs come first.
constexpr auto kComments = std::to_array<Comment>({
    {"{{!--", "--", "}}"}, {"{{!", "", "}}"}, {"{{/*", "*/", "}}"}, {"{{- /*", "*/", "}}"},
    {"{{--", "--", "}}"}, {"{#", "", "#}"}, {"<%--", "--", "%>"}, {"<%#", "", "%>"}, {"@*", "", "*@"},
});

bool among(std::string_view signs, char sign) { return signs.find(sign) != std::string_view::npos; }

std::optional<Slot> comment_at(std::string_view text, std::size_t at) {
    const auto signs = std::ranges::find_if(kComments, [&](const Comment& known) { return text.substr(at).starts_with(known.open); });
    if (signs == kComments.end()) return std::nullopt;
    const std::string_view near = text.substr(at + signs->open.size(), kLongestSlot);
    const std::size_t end = near.find(signs->end);
    const std::size_t close = end == std::string_view::npos ? end : near.find(signs->close, end + signs->end.size());
    if (close == std::string_view::npos) return std::nullopt;
    const std::size_t to = at + signs->open.size() + close + signs->close.size();
    return Slot{at, to, to, to, Holds::comment};
}

// "${{ name }}" and "{{{ page }}}" have a sign more.
Slot with_its_signs(Slot slot, std::string_view text) {
    const bool has_dollar = slot.from > 0 && text[slot.from - 1] == '$' && text[slot.from + 1] == '{';
    const bool has_three = text.substr(slot.from).starts_with("{{{") && slot.to < text.size() && text[slot.to] == '}';
    if (has_dollar) --slot.from;
    if (has_three) ++slot.to;
    return slot;
}

// "{{-", "{{#each", "-%}": the signs at both ends say how to read it and are no
// words. With some of them it is a step, such as the start of a loop.
void take_off_signs(Slot& slot, const Signs& signs, std::string_view text) {
    while (slot.inside < slot.close && among(signs.more_open, text[slot.inside])) {
        if (among("#/", text[slot.inside])) slot.holds = Holds::step;
        ++slot.inside;
    }
    while (slot.close > slot.inside && among(signs.more_close, text[slot.close - 1])) --slot.close;
}

// Nothing when the signs do not close, or when others open before that: then
// somebody is still typing here.
std::optional<Slot> words_at(std::string_view text, std::size_t at) {
    const auto signs = std::ranges::find_if(kSigns, [&](const Signs& known) { return text.substr(at).starts_with(known.open); });
    if (signs == kSigns.end()) return std::nullopt;
    const std::string_view near = text.substr(at + signs->open.size(), kLongestSlot);
    const bool is_list = signs->open == "{{" && !near.empty() && near.front() >= '0' && near.front() <= '9'; // "{{1,2},{3,4}}"
    if (is_list) return std::nullopt;
    const std::size_t length = near.find(signs->close);
    if (length == std::string_view::npos || near.substr(0, length).find(signs->open) != std::string_view::npos) return std::nullopt;
    Slot slot{at, at + signs->open.size(), at + signs->open.size() + length, 0, signs->open == "{%" ? Holds::step : Holds::words};
    slot.to = slot.close + signs->close.size();
    take_off_signs(slot, *signs, text);
    return with_its_signs(slot, text);
}

void paint_words(Painter& painter, const Slot& slot, std::string_view inside, const Language& words) {
    painter.fill(slot.inside, slot.close, Kind::plain);
    for (const Span& span : scan(words, inside)) {
        painter.fill(slot.inside + static_cast<std::size_t>(span.from), slot.inside + static_cast<std::size_t>(span.to), span.kind);
    }
    if (slot.holds != Holds::step) return;
    const std::size_t tag = std::min(inside.find_first_not_of(" \t\r\n"), inside.size());
    const std::size_t end = std::min(inside.find_first_of(" \t\r\n(", tag), inside.size());
    painter.fill(slot.inside + tag, slot.inside + end, Kind::keyword);
}

// The word in front of the bracket, and C# in its simple colours.
void paint_code(Painter& painter, const Slot& slot, const text::Text& text) {
    const std::size_t word = text.slice(slot.from, slot.inside).find_first_of(" \t\r\n{");
    if (word > 1) painter.fill(slot.from, slot.from + word, Kind::keyword);
    const TSRange part{point(text.position(slot.inside)), point(text.position(slot.close)), static_cast<std::uint32_t>(slot.inside),
                       static_cast<std::uint32_t>(slot.close)};
    painter.fill(slot.inside, slot.close, Kind::plain);
    painter.add(scan(language_by_id("csharp"), text, painter.lines(), {part}));
}

using Read = std::optional<Slot> (*)(std::string_view text, std::size_t at);

// `starts` are the signs one of `reads` can begin with.
std::vector<Slot> read_all(std::string_view text, std::string_view starts, std::initializer_list<Read> reads) {
    std::vector<Slot> out;
    for (std::size_t at = text.find_first_of(starts); at != std::string_view::npos;) {
        std::optional<Slot> slot;
        for (const Read read : reads) {
            if (!slot) slot = read(text, at);
        }
        if (slot) out.push_back(*slot);
        at = text.find_first_of(starts, slot ? slot->to : at + 1);
    }
    return out;
}

} // namespace

std::vector<Slot> slots(std::string_view text) { return read_all(text, "{<", {comment_at, words_at}); }

std::vector<Slot> slots_of_page(std::string_view text) { return read_all(text, "{<@", {comment_at, words_at, code_at, directive_at}); }

std::vector<TSRange> between(const std::vector<Slot>& slots, const text::Text& text) {
    std::vector<TSRange> out;
    if (slots.empty()) return out;
    TSRange rest{{0, 0}, {UINT32_MAX, UINT32_MAX}, 0, UINT32_MAX};
    for (const Slot& slot : slots) {
        TSRange part = rest;
        part.end_byte = static_cast<std::uint32_t>(slot.from);
        part.end_point = point(text.position(slot.from));
        if (part.start_byte < part.end_byte) out.push_back(part);
        rest.start_byte = static_cast<std::uint32_t>(slot.to);
        rest.start_point = point(text.position(slot.to));
    }
    out.push_back(rest);
    return out;
}

void paint_slots(Painter& painter, const std::vector<Slot>& slots, const text::Text& text, const Language& file) {
    const Language& words = language_by_id(kSlotWords);
    std::size_t last = 0; // where the slot before this one ends
    for (auto slot = std::ranges::upper_bound(slots, painter.from(), {}, &Slot::to); slot != slots.end() && slot->from < painter.to(); ++slot) {
        // For the parser, "# made by {{ name }}" ends in front of the slot.
        const bool ends_a_line = !file.line_comment.empty() && slot->from > last && text.slice(slot->from - 1, slot->from) != "\n" &&
                                 painter.kind(slot->from - 1) == Kind::comment;
        const bool in_comment = slot->holds == Holds::comment || ends_a_line || painter.kind(slot->from) == Kind::comment;
        last = slot->to;
        painter.fill(slot->from, slot->to, in_comment ? Kind::comment : Kind::punctuation);
        if (in_comment) continue;
        if (slot->holds == Holds::code) paint_code(painter, *slot, text);
        else paint_words(painter, *slot, text.slice(slot->inside, slot->close), words);
    }
}

std::vector<Fold> folds_of(const std::vector<Slot>& slots, const text::Text& text, const Shape& shape) {
    std::vector<Fold> out;
    for (const Slot& slot : slots) {
        if (slot.holds != Holds::step && slot.holds != Holds::code) continue;
        const int first = text.position(slot.from).line;
        const int last = slot.holds == Holds::code ? text.position(slot.to).line : first;
        for (int line = first; line <= last; ++line) {
            // "{" alone on its line belongs to the line above.
            if (shape.blank(line) || (line > first && shape.first(line) == '{')) continue;
            const bool has_bracket_below = line + 1 < shape.line_count() && shape.first(line + 1) == '{';
            const int end = std::max(shape.last_deeper(line), has_bracket_below ? shape.last_deeper(line + 1) : line);
            if (end > line) out.push_back({line, end});
        }
    }
    return out;
}

} // namespace guoi::syntax
