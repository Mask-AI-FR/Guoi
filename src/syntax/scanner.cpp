#include "syntax/scanner.hpp"

#include "syntax/common_words.hpp"
#include "syntax/definitions.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>

namespace guoi::syntax {

namespace {

// A comment or a long text that began further up than this is not seen.
// Reading a huge file from its start for one screen would take longer than the
// mistake is worth.
constexpr int kLinesAbove = 500;

bool digit(char c) { return c >= '0' && c <= '9'; }
bool capital(char c) { return c >= 'A' && c <= 'Z'; }
bool small(char c) { return (c >= 'a' && c <= 'z') || static_cast<unsigned char>(c) >= 0x80; }
bool word_sign(char c) { return small(c) || capital(c) || digit(c) || c == '_'; }

bool is_in(const std::vector<std::string>& words, std::string_view word) { return std::ranges::find(words, word) != words.end(); }

// "336699", "fff"
bool is_colour(std::string_view name) {
    const bool fits = name.size() == 3 || name.size() == 4 || name.size() == 6 || name.size() == 8;
    return fits && name.find_first_not_of("0123456789abcdefABCDEF") == std::string_view::npos;
}

class LineScanner {
public:
    explicit LineScanner(const Language& language)
        : m_language(language),
          m_long{Long{language.block_open, language.block_close, Kind::comment}, Long{language.text_open, language.text_close, Kind::string}} {
        for (const std::string& word : language.keywords) {
            m_has_dashes = m_has_dashes || word.find('-', 1) != std::string::npos;
            if (is_in(language.names, word)) continue;
            m_words[language.any_case ? lower_case(word) : word] = is_in(language.own_types, word) ? Kind::type : kind_of_keyword(word, language.commands);
            m_has_signs = m_has_signs || !word_sign(word.front());
            m_has_macros = m_has_macros || word == "#define";
        }
    }

    // Nothing is open any more.
    void forget() { m_open = nullptr; }

    std::vector<Span> scan(std::string_view line) {
        m_spans.clear();
        m_is_sentence = false;
        // Only places leave this class, never words, so it can read a copy.
        if (m_language.any_case) line = m_small = lower_case(line);
        m_line = line;
        std::size_t at = 0;
        while (at < line.size()) at = step(at);
        if (!m_language.defines.empty()) add_definition();
        return std::move(m_spans);
    }

private:
    // What can go over several lines.
    struct Long {
        std::string_view open;
        std::string_view close;
        Kind kind;
    };

    [[nodiscard]] bool starts(std::size_t at, std::string_view sign) const { return !sign.empty() && m_line.substr(at).starts_with(sign); }

    std::size_t add(std::size_t from, std::size_t to, Kind kind) {
        if (from < to && kind != Kind::plain) m_spans.push_back({static_cast<int>(from), static_cast<int>(to), kind});
        return to;
    }

    // The word in front of a name says what it is. That wins over how the name
    // is written: "module Shop" is no type.
    void add_definition() {
        const std::optional<Definition> name = definition_in(m_language, m_line, m_spans);
        if (!name) return;
        std::erase_if(m_spans, [&](const Span& span) { return span.from < name->to && span.to > name->from; });
        const Kind kind = name->kind == SymbolKind::function  ? Kind::function
                          : name->kind == SymbolKind::type    ? Kind::type
                          : name->kind == SymbolKind::heading ? Kind::heading
                                                              : Kind::plain;
        add(static_cast<std::size_t>(name->from), static_cast<std::size_t>(name->to), kind);
        std::ranges::sort(m_spans, {}, &Span::from);
    }

    // Reads one thing and returns where the next begins.
    std::size_t step(std::size_t at) {
        if (m_open) return through(at, at, *m_open);
        for (const Long& piece : m_long) {
            if (starts(at, piece.open)) return through(at, at + piece.open.size(), piece);
        }
        const bool fresh = at == 0 || !word_sign(m_line[at - 1]); // not inside a word
        if (starts_comment(at, fresh)) return add(at, m_line.size(), Kind::comment);
        const char c = m_line[at];
        if (!m_language.sentences.empty()) watch_sentence(c);
        if (starts_quote(at, fresh)) return quoted(at);
        if (word_sign(c)) return word(at);
        if (c == '.' && begins_number(at)) return number(at);
        return name_behind_sign(at, fresh);
    }

    // "#" inside a word is no comment: think of a colour or a link.
    [[nodiscard]] bool starts_comment(std::size_t at, bool fresh) const {
        const bool is_first = m_line.find_first_not_of(" \t") == at;
        return (fresh && starts(at, m_language.line_comment)) || (is_first && starts(at, m_language.first_comment));
    }

    [[nodiscard]] bool starts_quote(std::size_t at, bool fresh) const {
        const bool is_apostrophe = m_line[at] == '\'' && !fresh; // "don't", "clock'event"
        return !is_apostrophe && m_language.quotes.find(m_line[at]) != std::string::npos;
    }

    // "@safe", ".shop", "#let". Any other sign stands for itself.
    std::size_t name_behind_sign(std::size_t at, bool fresh) {
        const char c = m_line[at];
        if (m_language.decorators && c == '@' && fresh) return decorator(at);
        if (m_language.styles && (c == '.' || c == '#') && (fresh || goes_on(at))) return selector(at);
        return m_has_signs ? word_with_sign(at) : at + 1;
    }

    // Behind "echo", or behind the ":" of "Anna -> Shop : start the oven",
    // stand words for people, until the next command.
    void watch_sentence(char c) {
        constexpr std::string_view kNextCommand = "&|){;";
        if (kNextCommand.find(c) != std::string_view::npos) m_is_sentence = false;
        if (is_in(m_language.sentences, std::string_view(&c, 1))) m_is_sentence = true;
    }

    // ".open" in ".shop.open"
    [[nodiscard]] bool goes_on(std::size_t at) const {
        return !m_spans.empty() && m_spans.back().kind == Kind::attribute && m_spans.back().to == static_cast<int>(at);
    }

    // ".shop", "#cart" and "#336699"
    std::size_t selector(std::size_t at) {
        const std::size_t end = end_of_name(at + 1);
        const std::string_view name = m_line.substr(at + 1, end - at - 1);
        if (m_line[at] == '#' && is_colour(name)) return add(at, end, Kind::number);
        return name.empty() || digit(name.front()) ? at + 1 : add(at + 1, end, Kind::attribute);
    }

    // Up to its end, or to the end of the line and on in the next one.
    std::size_t through(std::size_t from, std::size_t inside, const Long& piece) {
        const std::size_t close = m_line.find(piece.close, inside);
        m_open = close == std::string_view::npos ? &piece : nullptr;
        return add(from, m_open ? m_line.size() : close + piece.close.size(), piece.kind);
    }

    // A text without its closing sign is more likely an apostrophe.
    std::size_t quoted(std::size_t at) {
        for (std::size_t end = at + 1; end < m_line.size(); ++end) {
            if (m_line[end] == '\\') ++end;
            else if (m_line[end] == m_line[at]) return add(at, end + 1, Kind::string);
        }
        return at + 1;
    }

    // ".5", but not "shop.5", "f(1).5" and "1..5"
    [[nodiscard]] bool begins_number(std::size_t at) const {
        constexpr std::string_view kEnds = ").]";
        const bool goes_before = at > 0 && (word_sign(m_line[at - 1]) || kEnds.find(m_line[at - 1]) != std::string_view::npos);
        return !goes_before && at + 1 < m_line.size() && digit(m_line[at + 1]);
    }

    // "conf.d/10-shop", "/404.html", but "192.0.2.0/24"
    [[nodiscard]] bool goes_on_a_path(std::size_t at) const {
        return m_language.commands && at > 0 && m_line[at - 1] == '/' && (at == 1 || !digit(m_line[at - 2]));
    }

    std::size_t number(std::size_t at) {
        std::size_t end = at;
        const auto goes_on = [&] {
            const bool has_more = m_line[end] == '.' && end + 1 < m_line.size() && digit(m_line[end + 1]); // not "1..9", not "1."
            return has_more || word_sign(m_line[end]);
        };
        while (end < m_line.size() && goes_on()) ++end;
        if (m_language.styles && m_line.substr(end).starts_with('%')) ++end;
        return add(at, end, goes_on_a_path(at) ? Kind::plain : Kind::number);
    }

    // Behind the last sign of a name. Where one keyword has a dash, like
    // "align-items", every name can have one.
    [[nodiscard]] std::size_t end_of_name(std::size_t at) const {
        const bool can_have_dash = m_has_dashes || m_language.commands;
        while (at < m_line.size() && (word_sign(m_line[at]) || (can_have_dash && m_line[at] == '-'))) ++at;
        return at;
    }

    // "listen" in "listen 80;" and in "server { listen 80; }", and the name of
    // "<Directory /srv>". A value goes on: "/srv/shop", "shop.org", "a=1".
    [[nodiscard]] bool is_command(std::size_t at, std::size_t end) const {
        constexpr std::string_view kBehind = " \t;{>";
        if (end < m_line.size() && kBehind.find(m_line[end]) == std::string_view::npos) return false;
        if (m_line.substr(0, at).find_first_not_of(" \t</") == std::string_view::npos) return true;
        const std::size_t before = m_line.find_last_not_of(" \t", at - 1);
        return before + 1 < at && (m_line[before] == ';' || m_line[before] == '{');
    }

    std::size_t word(std::size_t at) {
        if (digit(m_line[at])) return number(at);
        const std::size_t end = end_of_name(at);
        if (m_language.commands && is_command(at, end)) return add(at, end, Kind::keyword);
        const auto known = m_words.find(m_line.substr(at, end - at));
        if (m_is_sentence && (known == m_words.end() || known->second != Kind::constant)) return end;
        m_is_sentence = m_is_sentence || is_in(m_language.sentences, m_line.substr(at, end - at));
        if (known == m_words.end() || is_only_a_name(at, end, known->second)) return add(at, end, kind_of_name(at, end));
        return add(at, end, known->second == Kind::keyword && holds_types(end) ? Kind::type : known->second);
    }

    // The language has this word, but here somebody gave it to a thing of theirs.
    [[nodiscard]] bool is_only_a_name(std::size_t at, std::size_t end, Kind kind) const {
        return is_piece_of_value(at, end) || (!is_value(kind) && (has_name_sign(at) || is_set(end)));
    }

    // "list" in "list<Item>", "bits" in "bits<4>"
    [[nodiscard]] bool holds_types(std::size_t end) const {
        return m_language.types && end + 1 < m_line.size() && m_line[end] == '<' && word_sign(m_line[end + 1]);
    }

    // "true" and "this" stay what they are behind every sign.
    [[nodiscard]] static bool is_value(Kind kind) { return kind == Kind::constant || kind == Kind::plain; }

    // In settings a path or an address is one value: "http://orders",
    // "/srv/http", "server.example.org".
    [[nodiscard]] bool is_piece_of_value(std::size_t at, std::size_t end) const {
        constexpr std::string_view kGlue = "/.:";
        const char before = at > 0 ? m_line[at - 1] : ' ';
        const char behind = end < m_line.size() ? m_line[end] : ' ';
        return m_language.commands && (kGlue.find(before) != std::string_view::npos || kGlue.find(behind) != std::string_view::npos);
    }

    // "$order", "?order", "%order", "@order", and "list.order" in code: a name,
    // even when the language has such a word.
    [[nodiscard]] bool has_name_sign(std::size_t at) const {
        if (at == 0) return false;
        const char before = m_line[at - 1];
        const bool is_code = m_language.calls || m_language.types;
        if (before == ':') return m_language.calls && m_language.any_case; // "(o:Order)" of Cypher
        if (before == '.') return is_code && (at == 1 || m_line[at - 2] != '.'); // but "1..end"
        return before == '$' || before == '?' || before == '%' || before == '@';
    }

    // "dir" in "set dir=C:", "class" in "f(class='open')"
    [[nodiscard]] bool is_set(std::size_t end) const {
        constexpr std::string_view kNoEqual = "=>~";
        return end + 1 < m_line.size() && m_line[end] == '=' && kNoEqual.find(m_line[end + 1]) == std::string_view::npos;
    }

    // "Order(1)" makes an order, "shop.Order(1)" can be anything. In C and what
    // came from it, functions and macros are written like that too.
    [[nodiscard]] Kind kind_of_name(std::size_t at, std::size_t end) const {
        const std::string_view name = m_line.substr(at, end - at);
        const bool is_called = m_language.calls && end < m_line.size() && m_line[end] == '(';
        const bool is_inside = at > 0 && m_line[at - 1] == '.';
        if (is_called) return is_named_like_type(name) && !is_inside && !m_has_macros ? Kind::type : Kind::function;
        if (!is_named_like_type(name)) return kind_of_capitals(name, end);
        return (is_inside && is_part(at)) || is_field(at, end) ? Kind::plain : Kind::type;
    }

    // "Order", "T" and "size_t"
    [[nodiscard]] bool is_named_like_type(std::string_view name) const {
        const bool has_capital = capital(name.front()) && (name.size() == 1 || std::ranges::any_of(name, small));
        return m_language.types && (has_capital || name.ends_with("_t"));
    }

    // "LIMIT" is a value that never changes, but "JSON::Serializable" a type.
    [[nodiscard]] Kind kind_of_capitals(std::string_view name, std::size_t end) const {
        if (!m_language.types || !capital(name.front())) return Kind::plain;
        return m_line.substr(end).starts_with("::") ? Kind::type : Kind::constant;
    }

    // "item.Price" and "items[0].Price" belong to a thing, "Gee.List" to a
    // type or a module. Languages without calls describe only types.
    [[nodiscard]] bool is_part(std::size_t at) const {
        if (!m_language.calls || at < 2) return false;
        std::size_t start = at - 1;
        while (start > 0 && word_sign(m_line[start - 1])) --start;
        if (start == at - 1) return m_line[at - 2] == ')' || m_line[at - 2] == ']';
        return !capital(m_line[start]);
    }

    // "Price" in "{ Price: int }". But the "T" of "<K, T: Display>" is a type,
    // and so is "Error" in "except Error:".
    [[nodiscard]] bool is_field(std::size_t at, std::size_t end) const {
        constexpr std::string_view kBefore = "{(,;";
        const std::string_view behind = m_line.substr(end);
        if (end - at < 2 || !behind.starts_with(':') || behind.starts_with("::")) return false;
        const std::size_t before = at == 0 ? std::string_view::npos : m_line.find_last_not_of(" \t", at - 1);
        return before == std::string_view::npos || kBefore.find(m_line[before]) != std::string_view::npos;
    }

    // "#let", "@article", "@font-face"
    std::size_t word_with_sign(std::size_t at) {
        const std::size_t end = end_of_name(at + 1);
        const auto known = m_words.find(m_line.substr(at, end - at));
        m_is_sentence = m_is_sentence || is_in(m_language.sentences, m_line.substr(at, end - at));
        return known == m_words.end() ? at + 1 : add(at, end, known->second);
    }

    // "@safe", "@:keep", "@react.component"
    std::size_t decorator(std::size_t at) {
        std::size_t end = at + 1;
        if (starts(end, ":")) ++end;
        const std::size_t name = end;
        while (end < m_line.size() && (word_sign(m_line[end]) || m_line[end] == '.')) ++end;
        return end > name ? add(at, end, Kind::decorator) : at + 1;
    }

    const Language& m_language;
    std::array<Long, 2> m_long;
    std::map<std::string, Kind, std::less<>> m_words;
    bool m_has_signs = false;
    bool m_has_dashes = false;
    bool m_has_macros = false;
    bool m_is_sentence = false; // from here to the end of the line
    std::vector<Span> m_spans;
    std::string m_small;
    std::string_view m_line;
    const Long* m_open = nullptr; // what the line above did not close
};

Rows rows_for(Lines lines) {
    Rows out;
    out.first = lines.first;
    out.spans.resize(static_cast<std::size_t>(lines.count()));
    return out;
}

} // namespace

std::vector<Span> scan(const Language& language, std::string_view piece) { return LineScanner(language).scan(piece); }

bool is_comment(const Language& language, std::string_view line) {
    const std::size_t from = line.find_first_not_of(" \t");
    if (from == std::string_view::npos) return false;
    std::string start(line.substr(from));
    if (language.any_case) start = lower_case(start);
    const auto begins_with = [&](const std::string& sign) { return !sign.empty() && start.starts_with(sign); };
    return begins_with(language.line_comment) || begins_with(language.first_comment);
}

Rows scan_alone(const Language& language, const text::Text& text, Lines lines) {
    Rows out = rows_for(lines);
    LineScanner scanner(language);
    for (int line = lines.first; line < lines.last; ++line) {
        if (text.line_end(line) - text.line_start(line) > kLongestLine) continue;
        scanner.forget();
        out.spans[static_cast<std::size_t>(line - lines.first)] = scanner.scan(text.line(line));
    }
    return out;
}

Rows scan(const Language& language, const text::Text& text, Lines lines) {
    Rows out = rows_for(lines);
    const bool nothing_to_find = language.keywords.empty() && language.line_comment.empty() && language.block_open.empty();
    if (nothing_to_find) return out;
    LineScanner scanner(language);
    for (int line = std::max(0, lines.first - kLinesAbove); line < lines.last; ++line) {
        if (text.line_end(line) - text.line_start(line) > kLongestLine) continue;
        auto spans = scanner.scan(text.line(line));
        if (line >= lines.first) out.spans[static_cast<std::size_t>(line - lines.first)] = std::move(spans);
    }
    return out;
}

namespace {

// The colours of a piece of a line, for the whole line.
void add_moved(std::vector<Span>& to, const std::vector<Span>& piece, int column) {
    for (const Span& span : piece) to.push_back({span.from + column, span.to + column, span.kind});
}

} // namespace

Rows scan(const Language& language, const text::Text& text, Lines lines, const std::vector<TSRange>& parts) {
    Rows out = rows_for(lines);
    LineScanner scanner(language);
    for (const TSRange& part : parts) {
        const int last = std::min(static_cast<int>(part.end_point.row), lines.last - 1);
        for (int line = std::max(static_cast<int>(part.start_point.row), lines.first - kLinesAbove); line <= last; ++line) {
            const std::size_t start = text.line_start(line);
            const std::size_t from = std::max<std::size_t>(start, part.start_byte);
            const std::size_t to = std::min<std::size_t>(text.line_end(line), part.end_byte);
            if (from >= to || to - from > kLongestLine) continue;
            const std::vector<Span> spans = scanner.scan(text.slice(from, to));
            if (line >= lines.first) add_moved(out.spans[static_cast<std::size_t>(line - lines.first)], spans, static_cast<int>(from - start));
        }
    }
    return out;
}

} // namespace guoi::syntax
