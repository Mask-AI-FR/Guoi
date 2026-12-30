// How well a typed text fits a candidate. Every letter that matches earns
// points; the best way to place all letters wins. Candidates of the same
// quality get the same points, so the caller can order those by other means.
#include "complete/completer.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace guoi::complete {

namespace {

constexpr int kInPart = 10;     // a letter of a run that began where a part of the word begins
constexpr int kInRun = 4;       // a letter of a run that began in the middle of a part
constexpr int kAlone = 1;       // a letter on its own in the middle of a part
constexpr int kSameCase = 2;
constexpr int kLostCapital = -6; // somebody who types a capital means it
constexpr int kGap = -6;
constexpr int kAtStart = 10;
constexpr int kWholeWord = 40;
constexpr int kNever = -1'000'000;

constexpr std::size_t kMostTyped = 64;
constexpr std::size_t kMostCandidate = 192;
// Two letters in the middle of a word are chance, three are meant.
constexpr std::size_t kEnoughInside = 3;
// A letter in the middle of a part has to be this close behind the letter before
// it, as in "btn" for "button". Farther apart they only happen to be there:
// "sav" does not mean SpeechRecognitionAlternative.
constexpr std::size_t kNear = 4;

bool is_letter(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || static_cast<unsigned char>(c) >= 0x80; }
bool is_capital(char c) { return c >= 'A' && c <= 'Z'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }
char small(char c) { return is_capital(c) ? static_cast<char>(c + 32) : c; }

// "getUser_name2" has parts at g, U, n and 2.
bool part_begins(std::string_view word, std::size_t at) {
    if (at == 0) return true;
    const char before = word[at - 1];
    const char here = word[at];
    if (!is_letter(here)) return false;
    if (!is_letter(before)) return true;
    if (is_digit(here) != is_digit(before)) return true;
    if (!is_capital(here)) return false;
    // "HTTPServer": the S begins a part, the TTP do not.
    return !is_capital(before) || (at + 1 < word.size() && is_letter(word[at + 1]) && !is_capital(word[at + 1]) && !is_digit(word[at + 1]));
}

int case_points(char typed, char found) {
    if (typed == found) return kSameCase;
    return is_capital(typed) ? kLostCapital : 0;
}

bool letters_in_order(std::string_view typed, std::string_view word) {
    std::size_t next = 0;
    for (const char c : word) {
        if (next < typed.size() && small(c) == small(typed[next])) ++next;
    }
    return next == typed.size();
}

// The best placement of all typed letters, found one typed letter at a time.
class Placement {
public:
    Placement(std::string_view typed, std::string_view word) : m_typed(typed), m_word(word) {}

    int run(std::vector<int>* places) {
        for (std::size_t at = 0; at < m_word.size(); ++at) {
            m_begins[at] = part_begins(m_word, at);
            m_part[at] = m_begins[at] || at == 0 ? at : m_part[at - 1];
        }
        for (std::size_t letter = 0; letter < m_typed.size(); ++letter) place(letter);
        const std::size_t last = m_typed.size() - 1;
        Cell best;
        int end = -1;
        for (std::size_t at = last; at < m_word.size(); ++at) {
            if (cell(last, at).points > best.points) {
                best = cell(last, at);
                end = static_cast<int>(at);
            }
        }
        if (end < 0) return 0;
        if (places) follow_back(end, *places);
        return std::max(1, best.points);
    }

private:
    struct Cell {
        int points = kNever;
        int from = -1;       // where the letter before went
        bool in_part = false; // the run began where a part begins
    };

    Cell& cell(std::size_t letter, std::size_t at) { return m_cells[letter * kMostCandidate + at]; }

    // Also the first letter may sit inside a part, but then all must follow it.
    [[nodiscard]] bool may_begin(std::size_t at) const {
        if (m_begins[at]) return true;
        if (m_typed.size() < kEnoughInside || at + m_typed.size() > m_word.size()) return false;
        return std::equal(m_typed.begin(), m_typed.end(), m_word.begin() + static_cast<std::ptrdiff_t>(at),
                          [](char a, char b) { return small(a) == small(b); });
    }

    // The best end of the letters before that is close by and in the same part.
    [[nodiscard]] int near_end(std::size_t letter, std::size_t at) {
        int best = -1;
        int points = kNever;
        for (std::size_t back = 2; back <= kNear && at >= m_part[at] + back; ++back) {
            if (cell(letter, at - back).points > points) {
                points = cell(letter, at - back).points;
                best = static_cast<int>(at - back);
            }
        }
        return best;
    }

    [[nodiscard]] Cell first_letter(std::size_t at, int own) const {
        if (!may_begin(at)) return {};
        return {own + (m_begins[at] ? kInPart : kAlone) + (at == 0 ? kAtStart : 0), -1, m_begins[at]};
    }

    // The best end of the letters before that is at least one letter away.
    // `best` is the answer for the place before this one.
    [[nodiscard]] int far_end(std::size_t letter, std::size_t at, int best) {
        if (at < 2) return best;
        const int points = best < 0 ? kNever : cell(letter, static_cast<std::size_t>(best)).points;
        return cell(letter, at - 2).points > points ? static_cast<int>(at) - 2 : best;
    }

    void place(std::size_t letter) {
        int far = -1;
        for (std::size_t at = 0; at < m_word.size(); ++at) {
            if (letter > 0) far = far_end(letter - 1, at, far);
            Cell& here = cell(letter, at);
            here = Cell{};
            if (at < letter || small(m_typed[letter]) != small(m_word[at])) continue;
            const int own = case_points(m_typed[letter], m_word[at]);
            if (letter == 0) {
                here = first_letter(at, own);
                continue;
            }
            const int end = m_begins[at] || !is_letter(m_word[at]) ? far : near_end(letter - 1, at);
            if (end >= 0) here = {cell(letter - 1, static_cast<std::size_t>(end)).points + kGap + own + (m_begins[at] ? kInPart : kAlone), end, m_begins[at]};
            const Cell& before = cell(letter - 1, at - 1);
            const bool in_part = before.in_part || m_begins[at];
            const int joined = before.points + own + (in_part ? kInPart : kInRun);
            if (before.points > kNever && joined >= here.points) here = {joined, static_cast<int>(at) - 1, in_part};
        }
    }

    void follow_back(int end, std::vector<int>& places) {
        places.assign(m_typed.size(), 0);
        for (std::size_t letter = m_typed.size(); letter-- > 0;) {
            places[letter] = end;
            end = cell(letter, static_cast<std::size_t>(end)).from;
        }
    }

    std::string_view m_typed;
    std::string_view m_word;
    std::array<bool, kMostCandidate> m_begins{};
    std::array<std::size_t, kMostCandidate> m_part{}; // where the part begins that a letter is in
    // Only the used part is written, so the size costs nothing.
    std::array<Cell, kMostTyped * kMostCandidate>& m_cells = scratch();

    static std::array<Cell, kMostTyped * kMostCandidate>& scratch() {
        static thread_local std::array<Cell, kMostTyped * kMostCandidate> cells;
        return cells;
    }
};

} // namespace

int fit(std::string_view typed, std::string_view candidate, std::vector<int>* places) {
    if (places) places->clear();
    if (typed.empty()) return 1;
    if (typed.size() > kMostTyped || typed.size() > candidate.size()) return 0;
    const int whole = typed.size() == candidate.size() ? kWholeWord : 0;
    // The usual case, and the only one that needs no search.
    if (candidate.starts_with(typed)) {
        if (places) {
            for (std::size_t i = 0; i < typed.size(); ++i) places->push_back(static_cast<int>(i));
        }
        return kAtStart + static_cast<int>(typed.size()) * (kInPart + kSameCase) + whole;
    }
    const std::string_view word = candidate.substr(0, kMostCandidate);
    if (!letters_in_order(typed, word)) return 0;
    const int points = Placement(typed, word).run(places);
    return points == 0 ? 0 : points + whole;
}

} // namespace guoi::complete
