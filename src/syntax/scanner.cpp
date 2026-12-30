#include "syntax/scanner.hpp"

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

// As in the languages with a parser: these are values, and "this" is too often
// there to have a colour.
constexpr auto kConstants = std::to_array<std::string_view>({"false", "inf", "na", "nan", "nil", "none", "nothing", "null", "nullptr", "true", "undefined"});
constexpr auto kPlainWords = std::to_array<std::string_view>({"base", "me", "self", "super", "this"});
constexpr auto kBasicTypes = std::to_array<std::string_view>(
    {"bit", "bit_vector", "bits", "bool", "boolean", "byte", "bytes", "char", "character", "complex", "cstring", "dag", "date",
     "decimal", "double", "f16", "f32", "f64", "felt252", "float", "float32", "float64", "hex", "i1", "i128", "i16", "i32", "i64", "i8",
     "int", "int16", "int32", "int64", "int8", "integer", "io", "logic", "logical", "long", "longint", "memref", "nat", "natural", "number",
     "positive", "ptr", "real", "reg", "sbyte", "short", "shortint", "signed", "size_t", "std_logic", "std_logic_vector", "string", "tensor", "text",
     "tristate", "u128", "u16", "u256", "u32", "u64", "u8", "ubyte", "uint", "uint16", "uint32", "uint64", "uint8", "ulong", "unsigned",
     "ushort", "vector", "void", "wire"});
// In settings. In other languages "on" is a word like "for".
constexpr auto kSwitches = std::to_array<std::string_view>({"no", "off", "on", "yes"});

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

Kind kind_of(const std::string& keyword, bool is_setting) {
    const std::string word = lower_case(keyword.starts_with('#') ? keyword.substr(1) : keyword); // "#true" of KDL
    const auto is_one_of = [&](const auto& words) { return std::ranges::find(words, word) != words.end(); };
    if (is_one_of(kConstants) || (is_setting && is_one_of(kSwitches))) return Kind::constant;
    if (is_one_of(kBasicTypes)) return Kind::type;
    return is_one_of(kPlainWords) ? Kind::plain : Kind::keyword;
}

class LineScanner {
public:
    explicit LineScanner(const Language& language)
        : m_language(language),
          m_long{Long{language.block_open, language.block_close, Kind::comment}, Long{language.text_open, language.text_close, Kind::string}} {
        for (const std::string& word : language.keywords) {
            m_has_dashes = m_has_dashes || word.find('-', 1) != std::string::npos;
            if (is_in(language.names, word)) continue;
            m_words[language.any_case ? lower_case(word) : word] = is_in(language.own_types, word) ? Kind::type : kind_of(word, language.commands);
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
        // "#" inside a word is no comment: think of a colour or a link.
        const bool fresh = at == 0 || !word_sign(m_line[at - 1]);
        const bool is_first = m_line.find_first_not_of(" \t") == at;
        const bool is_comment = (fresh && starts(at, m_language.line_comment)) || (is_first && starts(at, m_language.first_comment));
        if (is_comment) return add(at, m_line.size(), Kind::comment);
        const char c = m_line[at];
        if (!m_language.sentences.empty()) watch_sentence(c);
        const bool is_apostrophe = c == '\'' && !fresh; // "don't", "clock'event"
        if (!is_apostrophe && m_language.quotes.find(c) != std::string::npos) return quoted(at);
        if (word_sign(c)) return word(at);
        if (c == '.' && begins_number(at)) return number(at);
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

    std::size_t number(std::size_t at) {
        std::size_t end = at;
        const auto goes_on = [&] {
            const bool has_more = m_line[end] == '.' && end + 1 < m_line.size() && digit(m_line[end + 1]); // not "1..9", not "1."
            return has_more || word_sign(m_line[end]);
        };
        while (end < m_line.size() && goes_on()) ++end;
        if (m_language.styles && m_line.substr(end).starts_with('%')) ++end;
        // "conf.d/10-shop", "/404.html", but "192.0.2.0/24"
        const bool is_path = m_language.commands && at > 0 && m_line[at - 1] == '/' && (at == 1 || !digit(m_line[at - 2]));
        return add(at, end, is_path ? Kind::plain : Kind::number);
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
        const bool is_known = known != m_words.end() && !is_piece_of_value(at, end) && (is_value(known->second) || !(has_name_sign(at) || is_set(end)));
        if (is_known) return add(at, end, known->second == Kind::keyword && holds_types(end) ? Kind::type : known->second);
        return add(at, end, kind_of_name(at, end));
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
        const bool is_type = m_language.types && ((capital(name.front()) && (name.size() == 1 || std::ranges::any_of(name, small))) || name.ends_with("_t"));
        const bool is_called = m_language.calls && end < m_line.size() && m_line[end] == '(';
        const bool is_inside = at > 0 && m_line[at - 1] == '.';
        if (is_called) return is_type && !is_inside && !m_has_macros ? Kind::type : Kind::function;
        if (is_type && ((is_inside && is_part(at)) || is_field(at, end))) return Kind::plain;
        const bool holds_more = m_language.types && m_line.substr(end).starts_with("::"); // "JSON::Serializable"
        if (is_type || (holds_more && capital(name.front()))) return Kind::type;
        return m_language.types && capital(name.front()) ? Kind::constant : Kind::plain;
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

bool is_basic_type(std::string_view word) { return std::ranges::find(kBasicTypes, lower_case(word)) != kBasicTypes.end(); }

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
            for (Span span : scanner.scan(text.slice(from, to))) {
                const int column = static_cast<int>(from - start);
                if (line >= lines.first) out.spans[static_cast<std::size_t>(line - lines.first)].push_back({span.from + column, span.to + column, span.kind});
            }
        }
    }
    return out;
}

} // namespace guoi::syntax
