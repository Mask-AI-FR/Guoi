#include "project/fit.hpp"

#include "project/order.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <string>

namespace guoi::project {

namespace {

constexpr int kNext = Fit::kMostForLetter; // right after the letter before it
constexpr int kPart = 180;                 // first of the name, or of a folder in the path
constexpr int kWord = 160;                 // after "-", "_", "." or a space
constexpr int kCapital = 140;              // "T" in "FooterTest"
constexpr int kDigit = 120;                // "2" in "file2"
constexpr int kGap = 2;                    // for each letter between two finds
constexpr int kEdge = 1;                   // for each letter before the first and after the last
constexpr std::size_t kMostLetters = 1500; // of a text; longer paths are cut
constexpr std::size_t kMostWanted = 1000;  // enough for a whole path that is pasted

bool is_small(char32_t c) { return c >= 'a' && c <= 'z'; }
bool is_capital(char32_t c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7); }
bool is_digit(char32_t c) { return c >= '0' && c <= '9'; }

// Nearly all names are plain letters, and there are very many names.
text::Decoded next_of(std::string_view text, std::size_t at) {
    const auto byte = static_cast<unsigned char>(text[at]);
    return byte < 0x80 ? text::Decoded{byte, 1} : text::decode(text, at);
}

int worth_after(char32_t before, char32_t now) {
    if (before == 0 || before == '/') return kPart;
    if (before == '-' || before == '_' || before == '.' || before == ' ') return kWord;
    if (is_capital(now) && !is_capital(before)) return kCapital;
    return is_digit(now) && !is_digit(before) ? kDigit : 0;
}

// The "S" of "HTTPServer" starts a word: only its next letter tells.
bool word_began_before(char32_t before_that, char32_t before, char32_t now) {
    return is_capital(before_that) && is_capital(before) && is_small(now);
}

} // namespace

Fit::Fit(std::string_view typed) {
    for (std::size_t at = 0; at < typed.size() && m_wanted.size() < kMostWanted;) {
        const text::Decoded one = text::decode(typed, at);
        at += static_cast<std::size_t>(one.bytes);
        if (const char32_t letter = fold(one.codepoint)) m_wanted.push_back(letter);
        if (one.codepoint == '/') m_name_from = m_wanted.size();
    }
}

std::size_t Fit::reach(std::string_view text, std::size_t from) const {
    for (std::size_t at = 0; at < text.size() && from < m_wanted.size();) {
        const text::Decoded one = next_of(text, at);
        at += static_cast<std::size_t>(one.bytes);
        if (fold(one.codepoint) == m_wanted[from]) ++from;
    }
    return from;
}

bool Fit::read(std::string_view text) {
    m_text.clear();
    m_skipped = 0;
    std::size_t found = 0; // how many wanted letters are there, in order
    char32_t before = 0, before_that = 0;
    for (std::size_t at = 0; at < text.size() && m_text.size() < kMostLetters;) {
        const text::Decoded one = next_of(text, at);
        const char32_t letter = fold(one.codepoint);
        const int byte = static_cast<int>(at);
        at += static_cast<std::size_t>(one.bytes);
        if (letter == 0) continue;
        if (found < m_wanted.size() && letter == m_wanted[found]) ++found;
        if (!m_text.empty() && word_began_before(before_that, before, one.codepoint)) m_text.back().worth = kCapital;
        if (found == 0) ++m_skipped;
        else m_text.push_back({letter, worth_after(before, one.codepoint), byte, one.bytes});
        before_that = before;
        before = one.codepoint;
    }
    return found == m_wanted.size() && found > 0;
}

void Fit::fill(Row& row, const Row* above, std::size_t wanted) {
    const std::size_t count = m_text.size();
    row.here.resize(count);
    row.best.resize(count);
    const int gap = wanted + 1 == m_wanted.size() ? kEdge : kGap;
    int best = kNone;
    for (std::size_t at = 0; at < count; ++at) {
        int here = kNone;
        if (m_text[at].letter == m_wanted[wanted]) {
            if (!above) here = m_text[at].worth - kEdge * (m_skipped + static_cast<int>(at));
            else if (at > 0) here = std::max(above->best[at - 1] + m_text[at].worth, above->here[at - 1] + kNext);
        }
        best = std::max(here, best - gap);
        row.here[at] = here;
        row.best[at] = best;
    }
}

int Fit::score(std::string_view text) {
    if (!read(text)) return kNone;
    if (m_rows.size() < 2) m_rows.resize(2);
    for (std::size_t i = 0; i < m_wanted.size(); ++i) fill(m_rows[i % 2], i == 0 ? nullptr : &m_rows[(i + 1) % 2], i);
    return m_rows[(m_wanted.size() + 1) % 2].best.back();
}

std::vector<int> Fit::places(std::string_view text) {
    if (!read(text)) return {};
    if (m_rows.size() < std::max<std::size_t>(m_wanted.size(), 2)) m_rows.resize(m_wanted.size());
    for (std::size_t i = 0; i < m_wanted.size(); ++i) fill(m_rows[i], i == 0 ? nullptr : &m_rows[i - 1], i);
    const std::vector<std::size_t> letters = best_places();
    std::vector<int> bytes;
    for (auto one = letters.rbegin(); one != letters.rend(); ++one) {
        for (int i = 0; i < m_text[*one].bytes; ++i) bytes.push_back(m_text[*one].byte + i);
    }
    return bytes;
}

// Back from the last letter: each one sits at the last place that gives the best score.
std::vector<std::size_t> Fit::best_places() const {
    std::vector<std::size_t> letters;
    bool right_before = false; // the letter found last counted as "next to this one"
    std::size_t at = m_text.size();
    for (std::size_t i = m_wanted.size(); i-- > 0;) {
        const Row& row = m_rows[i];
        do --at;
        while (at > 0 && (row.here[at] <= kNone / 2 || (!right_before && row.here[at] != row.best[at])));
        letters.push_back(at);
        right_before = i > 0 && at > 0 && row.here[at] == m_rows[i - 1].here[at - 1] + kNext;
    }
    return letters;
}

Fit::Whole Fit::whole(std::string_view name) const {
    std::size_t wanted = m_name_from;
    if (wanted == m_wanted.size()) return Whole::no;
    // The dot of ".gitignore" is easily forgotten.
    std::size_t at = name.starts_with('.') && m_wanted[wanted] != '.' ? 1 : 0;
    while (at < name.size() && wanted < m_wanted.size()) {
        const text::Decoded one = text::decode(name, at);
        at += static_cast<std::size_t>(one.bytes);
        const char32_t letter = fold(one.codepoint);
        if (letter != 0 && letter != m_wanted[wanted++]) return Whole::no;
    }
    if (wanted < m_wanted.size()) return Whole::no;
    if (at == name.size()) return Whole::name;
    return name[at] == '.' ? Whole::stem : Whole::start;
}

} // namespace guoi::project
