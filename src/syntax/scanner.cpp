#include "syntax/scanner.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>

namespace guoi::syntax {

namespace {

// A comment or a long text that began further up than this is not seen.
// Reading a huge file from its start for one screen would take longer than the
// mistake is worth.
constexpr int kLinesAbove = 500;

// As in the languages with a parser: these are values, and "this" is too often
// there to have a colour.
constexpr auto kConstants = std::to_array<std::string_view>({"false", "nil", "none", "nothing", "null", "true", "undefined"});
constexpr auto kPlainWords = std::to_array<std::string_view>({"base", "me", "self", "super", "this"});

bool digit(char c) { return c >= '0' && c <= '9'; }
bool capital(char c) { return c >= 'A' && c <= 'Z'; }
bool small(char c) { return (c >= 'a' && c <= 'z') || static_cast<unsigned char>(c) >= 0x80; }
bool word_sign(char c) { return small(c) || capital(c) || digit(c) || c == '_'; }

Kind kind_of(const std::string& keyword) {
    const std::string word = lower_case(keyword.starts_with('#') ? keyword.substr(1) : keyword); // "#true" of KDL
    if (std::ranges::find(kConstants, word) != kConstants.end()) return Kind::constant;
    return std::ranges::find(kPlainWords, word) != kPlainWords.end() ? Kind::plain : Kind::keyword;
}

class LineScanner {
public:
    explicit LineScanner(const Language& language)
        : m_language(language),
          m_long{Long{language.block_open, language.block_close, Kind::comment}, Long{language.text_open, language.text_close, Kind::string}} {
        for (const std::string& word : language.keywords) {
            m_words[language.any_case ? lower_case(word) : word] = kind_of(word);
            m_has_signs = m_has_signs || !word_sign(word.front());
            m_has_dashes = m_has_dashes || word.find('-', 1) != std::string::npos;
        }
    }

    std::vector<Span> scan(std::string_view line) {
        m_spans.clear();
        // Only places leave this class, never words, so it can read a copy.
        if (m_language.any_case) line = m_small = lower_case(line);
        m_line = line;
        std::size_t at = 0;
        while (at < line.size()) at = step(at);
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
        const bool is_apostrophe = c == '\'' && !fresh; // "don't", "clock'event"
        if (!is_apostrophe && m_language.quotes.find(c) != std::string::npos) return quoted(at);
        if (word_sign(c)) return word(at);
        if (m_language.decorators && c == '@' && fresh) return decorator(at);
        return m_has_signs ? word_with_sign(at) : at + 1;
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

    std::size_t number(std::size_t at) {
        std::size_t end = at;
        const auto goes_on = [&] {
            const bool has_more = m_line[end] == '.' && end + 1 < m_line.size() && digit(m_line[end + 1]); // not "1..9", not "1."
            return has_more || word_sign(m_line[end]);
        };
        while (end < m_line.size() && goes_on()) ++end;
        return add(at, end, Kind::number);
    }

    // Behind the last sign of a name. Where one keyword has a dash, like
    // "align-items", every name can have one.
    [[nodiscard]] std::size_t end_of_name(std::size_t at) const {
        while (at < m_line.size() && (word_sign(m_line[at]) || (m_has_dashes && m_line[at] == '-'))) ++at;
        return at;
    }

    std::size_t word(std::size_t at) {
        if (digit(m_line[at])) return number(at);
        const std::size_t end = end_of_name(at);
        const auto known = m_words.find(m_line.substr(at, end - at));
        const bool is_known = known != m_words.end() && (known->second != Kind::keyword || !has_name_sign(at));
        return add(at, end, is_known ? known->second : kind_of_name(at, end));
    }

    // "$order", "?order", "%order", "@order", and "list.order" in code: a name,
    // even when the language has such a word.
    [[nodiscard]] bool has_name_sign(std::size_t at) const {
        if (at == 0) return false;
        const char before = m_line[at - 1];
        const bool is_code = m_language.calls || m_language.types;
        if (before == '.') return is_code && (at == 1 || m_line[at - 2] != '.'); // but "1..end"
        return before == '$' || before == '?' || before == '%' || before == '@';
    }

    // "Order(1)" makes an order, "shop.Order(1)" can be anything.
    [[nodiscard]] Kind kind_of_name(std::size_t at, std::size_t end) const {
        const std::string_view name = m_line.substr(at, end - at);
        const bool is_type = m_language.types && capital(name.front()) && (name.size() == 1 || std::ranges::any_of(name, small));
        const bool is_called = m_language.calls && end < m_line.size() && m_line[end] == '(';
        const bool is_inside = at > 0 && m_line[at - 1] == '.';
        if (is_called) return is_type && !is_inside ? Kind::type : Kind::function;
        if (is_type) return Kind::type;
        return m_language.types && capital(name.front()) ? Kind::constant : Kind::plain;
    }

    // "#let", "@article", "@font-face"
    std::size_t word_with_sign(std::size_t at) {
        const std::size_t end = end_of_name(at + 1);
        const auto known = m_words.find(m_line.substr(at, end - at));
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
    std::vector<Span> m_spans;
    std::string m_small;
    std::string_view m_line;
    const Long* m_open = nullptr; // what the line above did not close
};

} // namespace

std::vector<Span> scan(const Language& language, std::string_view piece) { return LineScanner(language).scan(piece); }

Rows scan(const Language& language, const text::Text& text, Lines lines) {
    Rows out;
    out.first = lines.first;
    out.spans.resize(static_cast<std::size_t>(lines.count()));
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

} // namespace guoi::syntax
