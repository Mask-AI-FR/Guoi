#include "syntax/definitions.hpp"

#include "syntax/common_words.hpp"
#include "syntax/scanner.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>

namespace guoi::syntax {

namespace {

// What a defining word names. All others name a function.
constexpr auto kHeadings = std::to_array<std::string_view>({"background", "feature", "rule", "scenario"});
constexpr auto kModules = std::to_array<std::string_view>(
    {"lib", "library", "mod", "module", "namespace", "package", "program", "program-id", "report", "unit"});
constexpr auto kTypes = std::to_array<std::string_view>(
    {"abstract",  "annotation", "class",      "component", "covergroup",  "data",    "defclass", "entity",  "enum",      "exception", "grammar",
     "inductive", "interface",  "list",       "map",       "model",       "multiclass", "newtype", "object",  "record",    "resource",  "role",
     "rpc_service", "scalar",   "service",    "struct",    "structure",   "table",   "trait",    "type",    "typealias", "typedef",   "union"});
// These can stand as far left as the name whose body they begin.
constexpr auto kBodies = std::to_array<std::string_view>({"as", "begin", "exception", "is", "private"});
// With these in front of the name nothing is made here: "end function",
// "return function", "call function", "on error".
constexpr auto kNotInFront = std::to_array<std::string_view>({"call", "echo", "end", "error", "exit", "import", "return"});

template <std::size_t size>
bool is_one_of(std::string_view word, const std::array<std::string_view, size>& words) {
    return std::ranges::find(words, word) != words.end();
}

bool blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || static_cast<unsigned char>(c) >= 0x80;
}

bool letter_or_digit(char c) { return letter(c) || (c >= '0' && c <= '9'); }

SymbolKind kind_of(std::string_view word) {
    if (word.starts_with('#') || word.starts_with('@') || word.starts_with('%')) word.remove_prefix(1);
    if (is_one_of(word, kHeadings)) return SymbolKind::heading;
    if (is_one_of(word, kModules)) return SymbolKind::module;
    return is_one_of(word, kTypes) ? SymbolKind::type : SymbolKind::function;
}

// Reads what stands behind a defining word. In a Lisp a bracket can stand in
// front of the name: "(define (total prices)".
class Name {
public:
    Name(std::string_view line, std::size_t at, bool is_lisp) : m_line(line), m_at(at) { skip_signs(is_lisp); }

    [[nodiscard]] std::optional<Definition> read(SymbolKind kind) const {
        const bool is_quoted = here('"') || here('\'');
        const std::size_t from = is_quoted ? m_at + 1 : m_at;
        const std::size_t end = is_quoted ? m_line.find(m_line[m_at], from) : end_of_name();
        if (end == std::string_view::npos || end <= from) return std::nullopt;
        const std::optional<Definition> next = is_quoted ? std::nullopt : called_behind(end, kind);
        return next ? next : Definition{static_cast<int>(from), static_cast<int>(end), kind};
    }

    // "Scenario: Two cakes are sold", "Scenario Outline: Many cakes"
    [[nodiscard]] std::optional<Definition> read_sentence() const {
        const std::size_t colon = m_line.find(':', m_at);
        if (colon == std::string_view::npos) return std::nullopt;
        const bool is_title = std::ranges::all_of(m_line.substr(m_at, colon - m_at), [](char c) { return letter(c) || blank(c); });
        const std::size_t from = m_line.find_first_not_of(" \t\r", colon + 1);
        if (!is_title || from == std::string_view::npos) return std::nullopt;
        return Definition{static_cast<int>(from), static_cast<int>(m_line.find_last_not_of(" \t\r") + 1), SymbolKind::heading};
    }

private:
    [[nodiscard]] bool here(char c) const { return m_at < m_line.size() && m_line[m_at] == c; }
    [[nodiscard]] bool follows(std::size_t at, char c) const { return at + 1 < m_line.size() && m_line[at] == c && letter(m_line[at + 1]); }

    void skip_blanks() {
        while (m_at < m_line.size() && blank(m_line[m_at])) ++m_at;
    }

    // "function packet_t receive(": the name comes behind the type.
    [[nodiscard]] std::optional<Definition> called_behind(std::size_t end, SymbolKind kind) const {
        Name next = *this;
        next.m_at = end;
        next.skip_blanks();
        const std::size_t next_end = next.end_of_name();
        const bool is_called = next.m_at > end && next_end > next.m_at && next_end < m_line.size() && m_line[next_end] == '(';
        if (!is_called) return std::nullopt;
        return Definition{static_cast<int>(next.m_at), static_cast<int>(next_end), kind};
    }

    // "module.exports" and "class::make()"
    [[nodiscard]] bool only_uses() const { return (here('.') || here(':')) && m_at + 1 < m_line.size() && !blank(m_line[m_at + 1]); }

    // "function [7:0] total", "type, public :: order", "program-id. shop"
    void skip_signs(bool is_lisp) {
        if (only_uses()) return;
        skip_blanks();
        if (is_lisp && here('(')) ++m_at;
        if (!is_lisp && here('[')) m_at = std::min(m_line.find(']', m_at), m_line.size() - 1) + 1;
        skip_blanks();
        if (here(',')) m_at = std::min(m_line.find("::", m_at), m_line.size());
        if (here('.') || m_line.substr(m_at).starts_with("::")) m_at = std::min(m_line.find_first_not_of(":. \t", m_at), m_line.size());
    }

    // "total", "shop.total", "::shop::total", "greet-all", "empty?"
    [[nodiscard]] std::size_t end_of_name() const {
        std::size_t at = m_at;
        if (at >= m_line.size() || !letter(m_line[at])) return at;
        while (at < m_line.size()) {
            if (letter_or_digit(m_line[at]) || follows(at, '-') || follows(at, '.')) ++at;
            else if (m_line[at] == ':' && follows(at + 1, ':')) at += 2;
            else break;
        }
        const bool asks = at < m_line.size() && (m_line[at] == '?' || m_line[at] == '!');
        return asks ? at + 1 : at;
    }

    std::string_view m_line;
    std::size_t m_at;
};

// "^let" in the list means: only at the very start of a line, because further
// in it names something small.
bool defines(const Language& language, std::string_view word, bool starts_line) {
    return std::ranges::any_of(language.defines, [&](std::string_view known) {
        const bool only_outside = known.starts_with('^');
        if (only_outside) known.remove_prefix(1);
        if (only_outside && !starts_line) return false;
        return language.any_case ? lower_case(known) == lower_case(word) : known == word;
    });
}

// "real(8) function", "public(friend) fun": what stands in brackets behind a
// word belongs to it.
std::size_t behind_brackets(std::string_view line, std::size_t at) {
    int open = 0;
    for (std::size_t i = at; i < line.size(); ++i) {
        if (line[i] == '(') ++open;
        if (line[i] == ')') --open;
        if (open == 0) return line[i] == ')' ? i + 1 : at;
    }
    return at;
}

// The defining word of a line, in small letters, and where it ends.
struct Lead {
    std::string word;
    std::size_t end = 0;
    bool is_lisp = false; // "(define"
};

// "public", "@keep" and "int" can stand in front of the name.
bool can_lead(Kind kind) { return kind == Kind::keyword || kind == Kind::decorator || kind == Kind::type; }
// Of the types only those that nobody has to define: "int total(", not "Order(".
bool leads(Kind kind, std::string_view word) { return can_lead(kind) && (kind != Kind::type || is_basic_type(word)); }

std::optional<Lead> lead_of(const Language& language, std::string_view line, const std::vector<Span>& spans) {
    std::optional<Lead> lead;
    std::size_t at = 0;
    for (const Span& span : spans) {
        const auto from = static_cast<std::size_t>(span.from);
        const auto to = static_cast<std::size_t>(span.to);
        if (from < at) continue; // in the brackets of the word before
        const std::string_view word = line.substr(from, to - from);
        // "(define", and "---- MODULE" of TLA+
        const bool is_next = line.substr(at, from - at).find_first_not_of(" \t(-") == std::string_view::npos;
        if (!is_next || !leads(span.kind, word)) break;
        if (is_one_of(lower_case(word), kNotInFront)) return std::nullopt;
        if (lead && line.substr(to).starts_with('(')) break; // the name itself: "function new("
        if (defines(language, word, from == 0)) lead = Lead{lower_case(word), to, from > 0 && line[from - 1] == '('};
        if (lead) lead->end = to;
        at = lead ? to : behind_brackets(line, to);
    }
    return lead;
}

// "let limit = 8" and "(define tax 0.2)" name a value, "let total prices =",
// "let total = (a, b) => a + b" and "(define (total prices)" a function.
bool names_value(const Lead& lead, std::string_view line, const Definition& name) {
    constexpr auto kSigns = std::to_array<std::string_view>({"=>", "->", "fun ", "lambda", "λ"});
    const std::string_view behind = line.substr(static_cast<std::size_t>(name.to));
    if (std::ranges::any_of(kSigns, [&](std::string_view sign) { return behind.find(sign) != std::string_view::npos; })) return false;
    if (lead.is_lisp) return lead.word == "define" && line[static_cast<std::size_t>(name.from) - 1] != '(';
    const std::size_t next = behind.find_first_not_of(" \t\r");
    return lead.word == "let" && (next == std::string_view::npos || behind[next] == '=' || behind[next] == ':');
}

std::string first_word(const std::string& line) {
    const std::size_t from = std::min(line.find_first_not_of(" \t"), line.size());
    std::size_t to = from;
    while (to < line.size() && letter_or_digit(line[to])) ++to;
    return lower_case(std::string_view(line).substr(from, to - from));
}

// "end", "endmodule"; but "ending = 3" is the line below the function.
bool ends_body(const Language& language, const std::string& word) {
    if (!word.starts_with("end")) return false;
    return std::ranges::any_of(language.keywords, [&](const std::string& known) { return lower_case(known) == word; });
}

// From this line on, the first one with something in it.
int next_full_line(const Shape& shape, int line) {
    while (line < shape.line_count() && shape.blank(line)) ++line;
    return line;
}

// Down to its last line. "begin", "is", "{" and a comment can stand alone below
// the name, as far left as the name itself.
int last_line_of(int first, const Language& language, const text::Text& text, const Shape& shape) {
    int last = shape.last_deeper(first);
    int seen = last;
    while (true) {
        const int next = next_full_line(shape, seen + 1);
        if (next >= shape.line_count() || shape.indent(next) != shape.indent(first)) return last;
        const std::string line = text.line(next);
        const std::string word = first_word(line);
        if (shape.closes(next) || ends_body(language, word)) return next;
        const bool goes_on = shape.first(next) == '{' || is_one_of(word, kBodies);
        if (!goes_on && !is_comment(language, line)) return last;
        // A comment belongs to what comes behind it.
        seen = shape.last_deeper(next);
        if (goes_on || seen > next) last = seen;
    }
}

// "member this.Run" and "def self.total" go by the last part of their name:
// how long the first one is.
int owner_of(const Lead& lead, std::string_view line, const Definition& name) {
    const std::string_view whole = line.substr(static_cast<std::size_t>(name.from), static_cast<std::size_t>(name.to - name.from));
    const std::size_t point = whole.find('.');
    const bool has_owner = point != std::string_view::npos && (lead.word == "member" || whole.starts_with("self."));
    return has_owner ? static_cast<int>(point) + 1 : 0;
}

FoundSymbol symbol_at(const Definition& name, const std::string& line, const Fold& lines, const text::Text& text) {
    const auto [first, last] = lines;
    Symbol symbol;
    symbol.name = line.substr(static_cast<std::size_t>(name.from), static_cast<std::size_t>(name.to - name.from));
    symbol.kind = name.kind;
    symbol.name_range = {{first, name.from}, {first, name.to}};
    symbol.first_line = first;
    symbol.last_line = last;
    return {std::move(symbol), static_cast<std::uint32_t>(text.line_start(first)), static_cast<std::uint32_t>(text.line_end(last))};
}

} // namespace

std::optional<Definition> definition_in(const Language& language, std::string_view line, const std::vector<Span>& spans) {
    const std::optional<Lead> lead = lead_of(language, line, spans);
    if (!lead) return std::nullopt;
    const SymbolKind kind = kind_of(lead->word);
    const Name name(line, lead->end, lead->is_lisp);
    std::optional<Definition> found = kind == SymbolKind::heading ? name.read_sentence() : name.read(kind);
    if (!found || names_value(*lead, line, *found)) return std::nullopt;
    found->from += owner_of(*lead, line, *found);
    return found;
}

std::optional<std::vector<Symbol>> definitions(const Language& language, const text::Text& text, const Shape& shape, const Pause& stop) {
    constexpr int kAtOnce = 4000;
    std::vector<FoundSymbol> found;
    if (language.defines.empty()) return std::vector<Symbol>{};
    for (int from = 0; from < text.line_count(); from += kAtOnce) {
        if (stop && stop()) return std::nullopt;
        const Rows rows = scan(language, text, {from, std::min(from + kAtOnce, text.line_count())});
        for (std::size_t i = 0; i < rows.spans.size(); ++i) {
            const std::vector<Span>& spans = rows.spans[i];
            if (spans.empty() || !can_lead(spans.front().kind)) continue;
            const int first = from + static_cast<int>(i);
            const std::string line = text.line(first);
            const std::optional<Definition> name = definition_in(language, line, spans);
            if (name) found.push_back(symbol_at(*name, line, {first, last_line_of(first, language, text, shape)}, text));
        }
    }
    return tidy(std::move(found));
}

std::vector<Fold> folds_of(const std::vector<Symbol>& definitions, const Shape& shape) {
    std::vector<Fold> out;
    for (const Symbol& symbol : definitions) {
        const bool has_end = symbol.last_line > symbol.first_line && shape.indent(symbol.last_line) == shape.indent(symbol.first_line);
        out.push_back({symbol.first_line, has_end ? symbol.last_line - 1 : symbol.last_line});
    }
    return out;
}

} // namespace guoi::syntax
