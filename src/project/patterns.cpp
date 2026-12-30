#include "project/patterns.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <optional>
#include <utility>

namespace guoi::project {

namespace {

using Piece = Patterns::Piece;
using Segment = Patterns::Segment;

constexpr std::string_view kSpecial = "*?[\\";

using IsKind = int (*)(int);
constexpr std::array<std::pair<std::string_view, IsKind>, 12> kKinds = {{
    {"alnum", std::isalnum}, {"alpha", std::isalpha}, {"blank", std::isblank}, {"cntrl", std::iscntrl},
    {"digit", std::isdigit}, {"graph", std::isgraph}, {"lower", std::islower}, {"print", std::isprint},
    {"punct", std::ispunct}, {"space", std::isspace}, {"upper", std::isupper}, {"xdigit", std::isxdigit}}};

// Turns the text of a pattern into pieces. Fails on what can never fit, such
// as "[a" without its end; Git treats those lines as if they were not there.
class Reader {
public:
    explicit Reader(std::string_view text) : m_text(text) {}

    std::optional<std::vector<Segment>> read() {
        while (m_at < m_text.size()) {
            const char c = m_text[m_at];
            if (c == '/') {
                finish_segment();
                ++m_at;
            } else if (c == '*') {
                add_star();
            } else if (!add_piece(c)) {
                return std::nullopt;
            }
        }
        finish_segment();
        // "a/**" fits what is inside "a", not "a" itself.
        if (m_out.back().any_depth && m_out.size() > 1) m_out.push_back({{Piece{Piece::Kind::many, 0, {}}}, false});
        return std::move(m_out);
    }

private:
    void finish_segment() {
        const bool all_stars = m_stars >= 2 && m_now.pieces.size() == 1;
        m_now.any_depth = all_stars;
        m_out.push_back(std::move(m_now));
        m_now = {};
        m_stars = 0;
    }

    void add_star() {
        // Several stars next to other signs mean the same as one.
        if (m_now.pieces.empty() || m_now.pieces.back().kind != Piece::Kind::many) {
            m_now.pieces.push_back({Piece::Kind::many, 0, {}});
            m_stars = 0;
        }
        ++m_stars;
        ++m_at;
    }

    bool add_piece(char c) {
        if (c == '?') {
            m_now.pieces.push_back({Piece::Kind::any, 0, {}});
            ++m_at;
            return true;
        }
        if (c == '[') return add_set();
        if (c == '\\') {
            if (++m_at == m_text.size()) return false;
            c = m_text[m_at];
            if (c == '/') return true; // the slash itself is next
        }
        m_now.pieces.push_back({Piece::Kind::character, c, {}});
        ++m_at;
        return true;
    }

    [[nodiscard]] char peek(std::size_t ahead) const { return m_at + ahead < m_text.size() ? m_text[m_at + ahead] : '\0'; }

    bool add_set() {
        Piece piece{Piece::Kind::set, 0, {}};
        ++m_at;
        const bool other_way = peek(0) == '!' || peek(0) == '^';
        if (other_way) ++m_at;
        int previous = 0; // where a range such as a-z starts; 0 = nowhere
        for (bool first = true; first || peek(0) != ']'; first = false) {
            if (m_at >= m_text.size() || !add_to_set(piece.set, previous)) return false;
        }
        ++m_at;
        if (other_way) piece.set.flip();
        piece.set.reset('/'); // only a slash fits a slash
        m_now.pieces.push_back(piece);
        return true;
    }

    // One member of a set: a character, the end of a range, or a [:kind:].
    bool add_to_set(std::bitset<256>& set, int& previous) {
        char c = m_text[m_at];
        if (c == '-' && previous != 0 && peek(1) != '\0' && peek(1) != ']') return add_range(set, std::exchange(previous, 0));
        if (c == '[' && peek(1) == ':') {
            const std::size_t end = m_text.find(']', m_at + 2);
            if (end == std::string_view::npos) return false;
            if (end > m_at + 2 && m_text[end - 1] == ':') {
                previous = 0;
                return add_kind(set, end);
            }
        }
        if (!take_character(c)) return false;
        previous = static_cast<unsigned char>(c);
        set.set(static_cast<std::size_t>(previous));
        return true;
    }

    // The "-z" of "a-z"; the "a" is known.
    bool add_range(std::bitset<256>& set, int from) {
        char to = 0;
        ++m_at;
        if (!take_character(to)) return false;
        for (int i = from; i <= static_cast<unsigned char>(to); ++i) set.set(static_cast<std::size_t>(i));
        return true;
    }

    bool add_kind(std::bitset<256>& set, std::size_t end) {
        const std::string_view name = m_text.substr(m_at + 2, end - m_at - 3);
        const auto kind = std::find_if(kKinds.begin(), kKinds.end(), [&](const auto& known) { return known.first == name; });
        if (kind == kKinds.end()) return false;
        for (int i = 0; i < 128; ++i) {
            if (kind->second(i)) set.set(static_cast<std::size_t>(i));
        }
        m_at = end + 1;
        return true;
    }

    bool take_character(char& c) {
        c = m_text[m_at];
        if (c == '\\' && ++m_at == m_text.size()) return false;
        c = m_text[m_at++];
        return true;
    }

    std::string_view m_text;
    std::size_t m_at = 0;
    std::vector<Segment> m_out;
    Segment m_now;
    int m_stars = 0;
};

bool accepts(const Piece& piece, char c) {
    switch (piece.kind) {
    case Piece::Kind::character: return piece.character == c;
    case Piece::Kind::any: return true;
    case Piece::Kind::set: return piece.set[static_cast<unsigned char>(c)];
    case Piece::Kind::many: return false;
    }
    return false;
}

// Goes back to the last "*" only, never to an earlier one. That is enough, and
// it keeps "*a*a*a*b" from taking for ever.
bool name_fits(const std::vector<Piece>& pieces, std::string_view name) {
    constexpr std::size_t kNone = std::string_view::npos;
    std::size_t piece = 0, at = 0, star = kNone, retry = 0;
    while (at < name.size()) {
        if (piece < pieces.size() && pieces[piece].kind == Piece::Kind::many) {
            star = piece++;
            retry = at;
        } else if (piece < pieces.size() && accepts(pieces[piece], name[at])) {
            ++piece;
            ++at;
        } else if (star != kNone) {
            piece = star + 1;
            at = ++retry;
        } else {
            return false;
        }
    }
    while (piece < pieces.size() && pieces[piece].kind == Piece::Kind::many) ++piece;
    return piece == pieces.size();
}

std::vector<std::string_view> split(std::string_view path) {
    std::vector<std::string_view> names;
    for (std::size_t slash = path.find('/'); slash != std::string_view::npos; slash = path.find('/')) {
        names.push_back(path.substr(0, slash));
        path.remove_prefix(slash + 1);
    }
    names.push_back(path);
    return names;
}

// The same idea one level up: "**" is the star, folder names are the letters.
bool path_fits(const std::vector<Segment>& segments, std::string_view path) {
    constexpr std::size_t kNone = std::string_view::npos;
    const std::vector<std::string_view> names = split(path);
    std::size_t segment = 0, at = 0, star = kNone, retry = 0;
    while (at < names.size()) {
        if (segment < segments.size() && segments[segment].any_depth) {
            star = segment++;
            retry = at;
        } else if (segment < segments.size() && name_fits(segments[segment].pieces, names[at])) {
            ++segment;
            ++at;
        } else if (star != kNone) {
            segment = star + 1;
            at = ++retry;
        } else {
            return false;
        }
    }
    while (segment < segments.size() && segments[segment].any_depth) ++segment;
    return segment == segments.size();
}

// Spaces at the end do not count, unless a backslash says so.
std::string_view without_last_spaces(std::string_view line) {
    std::size_t end = 0;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\') ++i;
        else if (line[i] == ' ') continue;
        end = std::min(i + 1, line.size());
    }
    return line.substr(0, end);
}

// "*.log": a star, and no other special character after it.
bool is_ending(std::string_view line) { return line.starts_with('*') && line.find_first_of(kSpecial, 1) == std::string_view::npos; }

} // namespace

Patterns::Patterns(std::string_view lines) {
    constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";
    if (lines.starts_with(kByteOrderMark)) lines.remove_prefix(kByteOrderMark.size());
    while (!lines.empty()) {
        const std::size_t end = std::min(lines.find('\n'), lines.size());
        std::string_view line = lines.substr(0, end);
        lines.remove_prefix(std::min(end + 1, lines.size()));
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (!line.starts_with('#')) add(without_last_spaces(line));
    }
}

void Patterns::add(std::string_view line) {
    One one;
    if (line.starts_with('!')) {
        one.keep = true;
        line.remove_prefix(1);
    }
    if (line.ends_with('/')) {
        one.folders_only = true;
        line.remove_suffix(1);
    }
    if (line.empty()) return;
    one.name_only = line.find('/') == std::string_view::npos;
    if (line.front() == '/') line.remove_prefix(1);
    if (one.name_only && is_ending(line)) {
        one.only_ending = true;
        one.start = line.substr(1);
        m_all.push_back(std::move(one));
        return;
    }
    std::size_t special = std::min(line.find_first_of(kSpecial), line.size());
    // "a**/b" is not "a" and then "**/b": what stands between two slashes stays together.
    if (special < line.size() && !one.name_only) special = line.rfind('/', special) + 1;
    one.start = line.substr(0, special);
    if (special < line.size()) {
        auto rest = Reader(line.substr(special)).read();
        if (!rest) return;
        one.rest = std::move(*rest);
    }
    m_all.push_back(std::move(one));
}

bool Patterns::fits(const One& one, std::string_view text) {
    if (one.only_ending) return text.ends_with(one.start);
    if (!text.starts_with(one.start)) return false;
    text.remove_prefix(one.start.size());
    if (one.rest.empty()) return text.empty();
    return one.name_only ? name_fits(one.rest.front().pieces, text) : path_fits(one.rest, text);
}

Patterns::Verdict Patterns::decide(std::string_view path, bool folder) const {
    const std::size_t slash = path.rfind('/');
    const std::string_view name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    for (auto one = m_all.rbegin(); one != m_all.rend(); ++one) {
        if (one->folders_only && !folder) continue;
        if (fits(*one, one->name_only ? name : path)) return one->keep ? Verdict::keep : Verdict::hide;
    }
    return Verdict::nothing;
}

} // namespace guoi::project
