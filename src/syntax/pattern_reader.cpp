#include "syntax/pattern_reader.hpp"

#include <charconv>
#include <utility>

namespace guoi::syntax {

namespace {

using Bytes = Pattern::Bytes;
using Kind = PatternPart::Kind;

Bytes from_to(unsigned first, unsigned last) {
    Bytes out;
    for (unsigned byte = first; byte <= last; ++byte) out.set(byte);
    return out;
}

Bytes one(char byte) { return from_to(static_cast<unsigned char>(byte), static_cast<unsigned char>(byte)); }

// Signs outside ASCII are several bytes; they count as letters here, which is
// right for every name and text the questions ask about.
const Bytes kDigits = from_to('0', '9');
const Bytes kLower = from_to('a', 'z');
const Bytes kUpper = from_to('A', 'Z');
const Bytes kLetters = kLower | kUpper | from_to(0x80, 0xFF);
const Bytes kSpaces = from_to('\t', '\r') | one(' ');
const Bytes kWord = kLetters | kDigits | one('_');
const Bytes kSigns = from_to('!', '/') | from_to(':', '@') | from_to('[', '`') | from_to('{', '~');

PatternPart byte_part(const Bytes& bytes) { return {Kind::byte, bytes, {}, 0, -1}; }

PatternPart repeated(PatternPart part, int least, int most) {
    PatternPart out{Kind::repeat, {}, {}, least, most};
    out.parts.push_back(std::move(part));
    return out;
}

// Regular expressions, by going down: choices, sequences, repeats, single things.
class Regular {
public:
    explicit Regular(std::string_view source) : m_source(source) {}

    std::optional<PatternPart> read() {
        PatternPart out = choice(0);
        if (m_bad || m_at != m_source.size()) return std::nullopt;
        return out;
    }

private:
    static constexpr int kDeepest = 50;
    static constexpr int kMostRepeats = 1000;

    [[nodiscard]] bool more() const { return m_at < m_source.size() && !m_bad; }
    [[nodiscard]] char peek() const { return m_at < m_source.size() ? m_source[m_at] : '\0'; }
    bool take(std::string_view text) {
        if (!m_source.substr(m_at).starts_with(text)) return false;
        m_at += text.size();
        return true;
    }

    PatternPart choice(int depth) {
        PatternPart out{Kind::choice, {}, {}, 0, -1};
        if (depth > kDeepest) m_bad = true;
        out.parts.push_back(sequence(depth));
        while (take("|")) out.parts.push_back(sequence(depth));
        return out.parts.size() == 1 ? std::move(out.parts.front()) : std::move(out);
    }

    PatternPart sequence(int depth) {
        PatternPart out;
        while (more() && peek() != '|' && peek() != ')') {
            if (take("(?i)")) {
                m_any_case = true;
                continue;
            }
            out.parts.push_back(repeat(single(depth)));
        }
        return out;
    }

    PatternPart repeat(PatternPart part) {
        while (more()) {
            if (take("*")) part = repeated(std::move(part), 0, -1);
            else if (take("+")) part = repeated(std::move(part), 1, -1);
            else if (take("?")) part = repeated(std::move(part), 0, 1);
            else if (peek() != '{' || !counted(part)) return part;
            take("?"); // "as few as possible" finds the same texts
        }
        return part;
    }

    // {2}, {2,} and {2,5}. Any other '{' is just that sign.
    bool counted(PatternPart& part) {
        const std::size_t close = m_source.find('}', m_at);
        if (close == std::string_view::npos) return false;
        const char* at = m_source.data() + m_at + 1;
        const char* end = m_source.data() + close;
        int least = 0;
        auto [next, error] = std::from_chars(at, end, least);
        if (error != std::errc{}) return false;
        int most = least;
        if (next != end && *next == ',') {
            most = -1;
            ++next;
            if (next != end) next = std::from_chars(next, end, most).ptr;
        }
        if (next != end || least > kMostRepeats || most > kMostRepeats) return false;
        m_at = close + 1;
        part = repeated(std::move(part), least, most);
        return true;
    }

    // Behind "(", with its ")".
    PatternPart group(int depth) {
        if (peek() == '?' && !take("?:")) m_bad = true; // looking ahead or behind
        PatternPart inner = choice(depth);
        if (!take(")")) m_bad = true;
        return inner;
    }

    PatternPart single(int depth) {
        if (take("(")) return group(depth + 1);
        if (take("[")) return byte_part(set());
        if (take("^")) return {Kind::start, {}, {}, 0, -1};
        if (take("$")) return {Kind::end, {}, {}, 0, -1};
        if (take("\\b")) return {Kind::edge, {}, {}, 0, -1};
        if (take("\\B")) return {Kind::no_edge, {}, {}, 0, -1};
        if (take(".")) return byte_part(~one('\n'));
        if (take("\\")) return byte_part(escaped());
        return sign();
    }

    // One sign for the reader, which outside ASCII is several bytes.
    PatternPart sign() {
        const auto byte = [&] { return static_cast<unsigned char>(peek()); };
        PatternPart out;
        out.parts.push_back(byte_part(cased(m_source[m_at++])));
        while (byte() >= 0x80 && byte() < 0xC0) out.parts.push_back(byte_part(one(m_source[m_at++])));
        return out;
    }

    [[nodiscard]] Bytes cased(char c) const {
        Bytes out = one(c);
        const auto byte = static_cast<unsigned char>(c);
        if (m_any_case && ((kLower | kUpper)[byte])) out.set(byte ^ 0x20u);
        return out;
    }

    // After a backslash. An unknown letter is refused rather than guessed.
    Bytes escaped() {
        if (!more()) {
            m_bad = true;
            return {};
        }
        const char c = m_source[m_at++];
        switch (c) {
        case 'd': return kDigits;
        case 'D': return ~kDigits;
        case 'w': return kWord;
        case 'W': return ~kWord;
        case 's': return kSpaces;
        case 'S': return ~kSpaces;
        case 'n': return one('\n');
        case 'r': return one('\r');
        case 't': return one('\t');
        default: break;
        }
        if (kLetters[static_cast<unsigned char>(c)] || kDigits[static_cast<unsigned char>(c)]) m_bad = true;
        return one(c);
    }

    Bytes set() {
        const bool all_but = take("^");
        Bytes out;
        bool first = true;
        while (more() && (first || peek() != ']')) {
            first = false;
            const char c = m_source[m_at++];
            const Bytes item = c == '\\' ? escaped() : cased(c);
            const bool range = item.count() <= 2 && peek() == '-' && m_at + 1 < m_source.size() && m_source[m_at + 1] != ']';
            if (!range) {
                out |= item;
                continue;
            }
            const char start = m_source[m_at - 1];
            ++m_at;
            char last = m_source[m_at++];
            if (last == '\\' && more()) last = m_source[m_at++];
            out |= range_of(start, last);
        }
        if (!take("]")) m_bad = true;
        return all_but ? ~out : out;
    }

    Bytes range_of(char first, char last) {
        const Bytes plain = from_to(static_cast<unsigned char>(first), static_cast<unsigned char>(last));
        if (plain.none()) m_bad = true;
        Bytes out = plain;
        if (!m_any_case) return out;
        for (unsigned byte = 0; byte < 256; ++byte) {
            if (plain[byte] && (kLower | kUpper)[byte]) out.set(byte ^ 0x20u);
        }
        return out;
    }

    std::string_view m_source;
    std::size_t m_at = 0;
    bool m_bad = false;
    bool m_any_case = false;
};

// Lua's patterns have no choices and no groups that repeat, so one loop does.
class Lua {
public:
    explicit Lua(std::string_view source) : m_source(source) {}

    std::optional<PatternPart> read() {
        PatternPart out;
        if (take('^')) out.parts.push_back({Kind::start, {}, {}, 0, -1});
        while (m_at < m_source.size() && !m_bad) {
            if (take('(') || take(')')) continue; // they only name a part of what was found
            if (m_at + 1 == m_source.size() && take('$')) {
                out.parts.push_back({Kind::end, {}, {}, 0, -1});
                break;
            }
            out.parts.push_back(repeat(byte_part(item())));
        }
        if (m_bad) return std::nullopt;
        return out;
    }

private:
    bool take(char c) {
        if (m_at >= m_source.size() || m_source[m_at] != c) return false;
        ++m_at;
        return true;
    }

    PatternPart repeat(PatternPart part) {
        if (take('*') || take('-')) return repeated(std::move(part), 0, -1);
        if (take('+')) return repeated(std::move(part), 1, -1);
        if (take('?')) return repeated(std::move(part), 0, 1);
        return part;
    }

    Bytes item() {
        if (take('.')) return ~Bytes();
        if (take('%')) return escaped();
        if (take('[')) return set();
        return one(m_source[m_at++]);
    }

    Bytes escaped() {
        if (m_at >= m_source.size()) {
            m_bad = true;
            return {};
        }
        const char c = m_source[m_at++];
        const bool all_but = kUpper[static_cast<unsigned char>(c)];
        Bytes out;
        switch (all_but ? c | 0x20 : c) {
        case 'a': out = kLetters; break;
        case 'd': out = kDigits; break;
        case 'l': out = kLower; break;
        case 'u': out = kUpper; break;
        case 'w': out = kLetters | kDigits; break;
        case 's': out = kSpaces; break;
        case 'p': out = kSigns; break;
        case 'x': out = kDigits | from_to('a', 'f') | from_to('A', 'F'); break;
        default:
            // %b and %f look for pairs and edges: not known here.
            if (kLetters[static_cast<unsigned char>(c)] || kDigits[static_cast<unsigned char>(c)]) m_bad = true;
            return one(c);
        }
        return all_but ? ~out : out;
    }

    Bytes set() {
        const bool all_but = take('^');
        Bytes out;
        bool first = true;
        while (m_at < m_source.size() && (first || m_source[m_at] != ']')) {
            first = false;
            if (take('%')) {
                out |= escaped();
                continue;
            }
            const char c = m_source[m_at++];
            if (m_at + 1 < m_source.size() && m_source[m_at] == '-' && m_source[m_at + 1] != ']') {
                out |= from_to(static_cast<unsigned char>(c), static_cast<unsigned char>(m_source[m_at + 1]));
                m_at += 2;
            } else {
                out |= one(c);
            }
        }
        if (!take(']')) m_bad = true;
        return all_but ? ~out : out;
    }

    std::string_view m_source;
    std::size_t m_at = 0;
    bool m_bad = false;
};

} // namespace

std::optional<PatternPart> read_regular(std::string_view source) { return Regular(source).read(); }
std::optional<PatternPart> read_lua(std::string_view source) { return Lua(source).read(); }

} // namespace guoi::syntax
