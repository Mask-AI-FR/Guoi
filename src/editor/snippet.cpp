#include "editor/snippet.hpp"

#include <algorithm>
#include <map>

namespace guoi::editor {

namespace {

struct Piece {
    bool place = false;
    int number = 0;
    std::string words; // plain text, or what a place starts with
};

class Reader {
public:
    explicit Reader(std::string_view written) : m_written(written) {}

    std::vector<Piece> pieces() {
        while (m_at < m_written.size()) {
            if (read_place()) continue;
            if (m_out.empty() || m_out.back().place) m_out.emplace_back();
            m_out.back().words += read_sign();
        }
        return std::move(m_out);
    }

private:
    [[nodiscard]] char sign(std::size_t at) const { return at < m_written.size() ? m_written[at] : '\0'; }

    // `\$`, `\}` and `\\` are the signs themselves.
    char read_sign() {
        const char next = sign(m_at + 1);
        if (sign(m_at) == '\\' && (next == '$' || next == '}' || next == '\\')) ++m_at;
        return m_written[m_at++];
    }

    // `$1`, `${1}` or `${1:words}`.
    bool read_place() {
        if (sign(m_at) != '$') return false;
        const std::size_t start = m_at;
        const bool braces = sign(m_at + 1) == '{';
        std::size_t at = m_at + (braces ? 2 : 1);
        const std::size_t digits = at;
        Piece piece{true, 0, {}};
        for (; sign(at) >= '0' && sign(at) <= '9'; ++at) piece.number = std::min(piece.number * 10 + (sign(at) - '0'), 100000);
        if (at == digits) return false;
        if (braces && sign(at) == ':') {
            m_at = at + 1;
            while (m_at < m_written.size() && sign(m_at) != '}') piece.words += read_sign();
            at = m_at;
        }
        if (braces && sign(at) != '}') {
            m_at = start; // never closed: it was no place
            return false;
        }
        m_at = at + (braces ? 1 : 0);
        m_out.push_back(std::move(piece));
        return true;
    }

    std::string_view m_written;
    std::size_t m_at = 0;
    std::vector<Piece> m_out;
};

} // namespace

Snippet read_snippet(std::string_view written, std::string_view indent, std::string_view step) {
    const std::vector<Piece> pieces = Reader(written).pieces();
    // `$1` says the same words as `${1:words}`, wherever that one stands.
    std::map<int, std::string> words;
    for (const Piece& piece : pieces) {
        if (piece.place && !piece.words.empty()) words.try_emplace(piece.number, piece.words);
    }
    Snippet out;
    const auto add = [&](const std::string& text) {
        for (const char sign : text) {
            if (sign == '\t') {
                out.text += step;
                continue;
            }
            out.text += sign;
            if (sign == '\n') out.text += indent;
        }
    };
    for (const Piece& piece : pieces) {
        const std::size_t from = out.text.size();
        add(piece.place ? words[piece.number] : piece.words);
        if (piece.place) out.places.push_back({piece.number, from, out.text.size()});
    }
    const bool has_end = std::any_of(out.places.begin(), out.places.end(), [](const SnippetPlace& place) { return place.number == 0; });
    if (!has_end && !out.places.empty()) out.places.push_back({0, out.text.size(), out.text.size()});
    return out;
}

} // namespace guoi::editor
