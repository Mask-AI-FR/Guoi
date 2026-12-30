#include "complete/snippet_text.hpp"

#include <cctype>

namespace guoi::complete {

namespace {

constexpr int kMaxDepth = 20; // places in places in places...

bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool in_variable(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

void put_plain(std::string& out, char c) {
    if (c == '$' || c == '}' || c == '\\') out.push_back('\\');
    out.push_back(c);
}

// The grammar of the Language Server Protocol, read from left to right.
class Reader {
public:
    Reader(std::string_view text, const SnippetWorld& world) : m_text(text), m_world(world) {}

    std::string run() {
        std::string out;
        while (!at_end()) read(out, '\0', 0);
        return out;
    }

private:
    [[nodiscard]] bool at_end() const { return m_at >= m_text.size(); }
    [[nodiscard]] char peek() const { return at_end() ? '\0' : m_text[m_at]; }

    // Reads up to `stop`. Inside a place only its text counts, not its places.
    void read(std::string& out, char stop, int depth) {
        while (!at_end() && (stop == '\0' || peek() != stop)) {
            const char c = m_text[m_at++];
            if (c == '\\' && !at_end()) put_plain(out, m_text[m_at++]);
            else if (c == '$') read_place(out, depth);
            else put_plain(out, c);
        }
    }

    void read_place(std::string& out, int depth) {
        if (is_digit(peek())) {
            const std::string number = read_while(is_digit);
            if (depth == 0) out += "$" + number;
            return;
        }
        if (in_variable(peek())) {
            for (const char c : value_of(read_while(in_variable))) put_plain(out, c);
            return;
        }
        if (peek() != '{' || depth > kMaxDepth) return put_plain(out, '$');
        ++m_at;
        if (is_digit(peek())) return read_numbered(out, depth);
        read_named(out, depth);
    }

    // ${1}, ${1:words}, ${1|one,two|}, ${1/pattern/words/}
    void read_numbered(std::string& out, int depth) {
        const std::string number = read_while(is_digit);
        std::string words;
        if (peek() == ':') {
            ++m_at;
            read(words, '}', depth + 1);
        } else if (peek() == '|') {
            ++m_at;
            read_first_choice(words);
        } else if (peek() == '/') {
            skip_transform();
        }
        if (peek() == '}') ++m_at;
        if (depth > 0) out += words;
        else out += words.empty() ? "$" + number : "${" + number + ":" + words + "}";
    }

    // ${NAME}, ${NAME:words}, ${NAME/pattern/words/}
    void read_named(std::string& out, int depth) {
        std::string value = value_of(read_while(in_variable));
        std::string words;
        if (peek() == ':') {
            ++m_at;
            read(words, '}', depth + 1);
        } else if (peek() == '/') {
            skip_transform();
        }
        if (peek() == '}') ++m_at;
        if (value.empty()) out += words;
        for (const char c : value) put_plain(out, c);
    }

    void read_first_choice(std::string& out) {
        bool first = true;
        while (!at_end() && peek() != '|') {
            char c = m_text[m_at++];
            if (c == ',') first = false;
            if (c == '\\' && !at_end()) c = m_text[m_at++];
            if (first) put_plain(out, c);
        }
        if (peek() == '|') ++m_at;
    }

    // Changing a filled-in text by a pattern is not supported: the text is taken
    // over as it is, which is what the person sees while typing it.
    void skip_transform() {
        for (int depth = 0; !at_end(); ++m_at) {
            const char c = peek();
            if (c == '\\') ++m_at;
            else if (c == '{') ++depth;
            else if (c == '}' && depth-- == 0) return;
        }
        m_at = m_text.size();
    }

    template <class Belongs>
    std::string read_while(Belongs belongs) {
        const std::size_t begin = m_at;
        while (!at_end() && belongs(m_text[m_at])) ++m_at;
        return std::string(m_text.substr(begin, m_at - begin));
    }

    [[nodiscard]] std::string value_of(const std::string& name) const {
        if (name == "TM_FILENAME") return m_world.file_name;
        if (name == "TM_FILENAME_BASE") return m_world.file_name.substr(0, m_world.file_name.find('.', 1));
        if (name == "TM_SELECTED_TEXT") return m_world.selected;
        return {};
    }

    std::string_view m_text;
    const SnippetWorld& m_world;
    std::size_t m_at = 0;
};

} // namespace

std::string simple_snippet(std::string_view snippet, const SnippetWorld& world) { return Reader(snippet, world).run(); }

std::string as_snippet(std::string_view plain) {
    std::string out;
    out.reserve(plain.size());
    for (const char c : plain) put_plain(out, c);
    return out;
}

namespace {

// From the `$` of a place to the last sign before its own words: "$1", "${1:".
std::size_t skip_place(std::string_view simple, std::size_t at) {
    const auto next_is = [simple, &at](char c) { return at + 1 < simple.size() && simple[at + 1] == c; };
    const bool braced = next_is('{');
    if (braced) ++at;
    while (at + 1 < simple.size() && is_digit(simple[at + 1])) ++at;
    if (braced && next_is(':')) ++at;
    return at;
}

} // namespace

std::string without_places(std::string_view simple) {
    std::string out;
    for (std::size_t at = 0; at < simple.size(); ++at) {
        const char c = simple[at];
        if (c == '\\' && at + 1 < simple.size()) {
            out.push_back(simple[++at]);
        } else if (c == '$') {
            at = skip_place(simple, at);
        } else if (c != '}') {
            out.push_back(c);
        }
    }
    return out;
}

} // namespace guoi::complete
