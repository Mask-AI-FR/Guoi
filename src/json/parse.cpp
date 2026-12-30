#include "json/json.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>

namespace guoi::json {

namespace {

// A language server or a broken file must not be able to use up the stack.
constexpr int kMaxDepth = 200;

class Parser {
public:
    explicit Parser(std::string_view text) : m_text(text) {}

    std::optional<Value> run(ParseError* error) {
        Value value;
        skip_blank();
        const bool good = read_value(value, 0) && (skip_blank(), m_at == m_text.size() || fail("text after the end"));
        if (good) return value;
        if (error) *error = {m_error_at, m_reason};
        return std::nullopt;
    }

private:
    bool fail(const char* reason) {
        if (m_reason.empty()) {
            m_reason = reason;
            m_error_at = std::min(m_at, m_text.size()); // it is past the end after a last backslash
        }
        return false;
    }

    [[nodiscard]] char peek() const { return m_at < m_text.size() ? m_text[m_at] : '\0'; }

    void skip_blank() {
        while (m_at < m_text.size()) {
            const char c = m_text[m_at];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++m_at;
            } else if (m_text.substr(m_at, 2) == "//") {
                m_at = std::min(m_text.find('\n', m_at), m_text.size());
            } else if (m_text.substr(m_at, 2) == "/*") {
                const std::size_t end = m_text.find("*/", m_at + 2);
                m_at = end == std::string_view::npos ? m_text.size() : end + 2;
            } else {
                return;
            }
        }
    }

    bool read_word(std::string_view word, Value value, Value& out) {
        if (m_text.substr(m_at, word.size()) != word) return fail("unknown word");
        m_at += word.size();
        out = std::move(value);
        return true;
    }

    bool read_value(Value& out, int depth) {
        if (depth > kMaxDepth) return fail("nested too deep");
        switch (peek()) {
        case '{': return read_object(out, depth);
        case '[': return read_array(out, depth);
        case '"': return read_string_value(out);
        case 't': return read_word("true", true, out);
        case 'f': return read_word("false", false, out);
        case 'n': return read_word("null", nullptr, out);
        case '\0': return fail("the end came too early");
        default: return read_number(out);
        }
    }

    bool read_object(Value& out, int depth) {
        Object object;
        ++m_at;
        for (skip_blank(); peek() != '}'; skip_blank()) {
            std::string key;
            if (peek() != '"') return fail("a name in quotes was expected");
            if (!read_string(key)) return false;
            skip_blank();
            if (peek() != ':') return fail("':' was expected");
            ++m_at;
            skip_blank();
            Value value;
            if (!read_value(value, depth + 1)) return false;
            object.emplace_back(std::move(key), std::move(value));
            if (!read_separator('}')) return false;
        }
        ++m_at;
        out = Value(std::move(object));
        return true;
    }

    bool read_array(Value& out, int depth) {
        Array array;
        ++m_at;
        for (skip_blank(); peek() != ']'; skip_blank()) {
            Value value;
            if (!read_value(value, depth + 1)) return false;
            array.push_back(std::move(value));
            if (!read_separator(']')) return false;
        }
        ++m_at;
        out = Value(std::move(array));
        return true;
    }

    bool read_separator(char closing) {
        skip_blank();
        if (peek() == ',') {
            ++m_at;
            return true;
        }
        return peek() == closing || fail("',' was expected");
    }

    // The signs from here on that can be part of a number.
    [[nodiscard]] std::string_view number_signs() const {
        const std::string_view rest = m_text.substr(m_at);
        return rest.substr(0, rest.find_first_not_of("0123456789+-.eE"));
    }

    bool read_number(Value& out) {
        const std::string_view signs = number_signs();
        if (signs.empty()) return fail("a value was expected");
        const char* const end = signs.data() + signs.size();
        // A whole number that is too big, such as one of 64 bits without a sign,
        // goes on below as a number that is nearly the same. It is not 0.
        std::int64_t integer = 0;
        if (const auto whole = std::from_chars(signs.data(), end, integer); whole.ptr == end && whole.ec == std::errc()) {
            m_at += signs.size();
            out = Value(integer);
            return true;
        }
        double number = 0;
        if (std::from_chars(signs.data(), end, number).ptr != end) return fail("a value was expected");
        m_at += signs.size();
        out = Value(number);
        return true;
    }

    bool read_string_value(Value& out) {
        std::string value;
        if (!read_string(value)) return false;
        out = Value(std::move(value));
        return true;
    }

    bool read_string(std::string& out) {
        ++m_at;
        while (true) {
            const std::size_t stop = m_text.find_first_of("\"\\", m_at);
            if (stop == std::string_view::npos) return fail("a text has no closing quote");
            out.append(m_text.substr(m_at, stop - m_at));
            m_at = stop + 1;
            if (m_text[stop] == '"') return true;
            if (!read_escape(out)) return false;
        }
    }

    bool read_escape(std::string& out) {
        const char c = peek();
        ++m_at;
        switch (c) {
        case '"': case '\\': case '/': out.push_back(c); return true;
        case 'b': out.push_back('\b'); return true;
        case 'f': out.push_back('\f'); return true;
        case 'n': out.push_back('\n'); return true;
        case 'r': out.push_back('\r'); return true;
        case 't': out.push_back('\t'); return true;
        case 'u': return read_unicode(out);
        default: return fail("unknown sign after '\\'");
        }
    }

    bool read_hex(std::uint32_t& unit) {
        if (m_at + 4 > m_text.size()) return fail("four digits were expected after '\\u'");
        const char* begin = m_text.data() + m_at;
        if (std::from_chars(begin, begin + 4, unit, 16).ptr != begin + 4) return fail("four digits were expected after '\\u'");
        m_at += 4;
        return true;
    }

    bool read_unicode(std::string& out) {
        std::uint32_t unit = 0;
        if (!read_hex(unit)) return false;
        if (unit >= 0xD800 && unit < 0xDC00 && m_text.substr(m_at, 2) == "\\u") {
            m_at += 2;
            std::uint32_t low = 0;
            if (!read_hex(low)) return false;
            if (low < 0xDC00 || low >= 0xE000) return fail("half of a character");
            unit = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
        }
        append(out, unit);
        return true;
    }

    static void append(std::string& out, std::uint32_t codepoint) {
        if (codepoint >= 0xD800 && codepoint < 0xE000) codepoint = 0xFFFD; // a lone half
        const auto put = [&out](std::uint32_t byte) { out.push_back(static_cast<char>(byte)); };
        if (codepoint < 0x80) {
            put(codepoint);
            return;
        }
        if (codepoint < 0x800) {
            put(0xC0 | codepoint >> 6);
        } else {
            if (codepoint < 0x10000) {
                put(0xE0 | codepoint >> 12);
            } else {
                put(0xF0 | codepoint >> 18);
                put(0x80 | (codepoint >> 12 & 0x3F));
            }
            put(0x80 | (codepoint >> 6 & 0x3F));
        }
        put(0x80 | (codepoint & 0x3F));
    }

    std::string_view m_text;
    std::size_t m_at = 0;
    std::size_t m_error_at = 0;
    std::string m_reason;
};

} // namespace

std::optional<Value> parse(std::string_view text, ParseError* error) { return Parser(text).run(error); }

} // namespace guoi::json
