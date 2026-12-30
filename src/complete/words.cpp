#include "complete/words.hpp"

#include "complete/completer.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <memory>
#include <unordered_set>

namespace guoi::complete {

namespace {

constexpr std::size_t kShortest = 3;
constexpr std::size_t kLongest = 60; // longer ones are keys and data, not names
constexpr std::size_t kMostPerFile = 20'000;
constexpr std::size_t kNearBytes = 64 * 1024;

bool is_digit(char c) { return c >= '0' && c <= '9'; }

// Cuts a text that arrives in blocks into names. A block may end in the middle
// of one. What begins with a digit is a number, with everything that follows.
template <class Take>
class Cutter {
public:
    Cutter(std::string_view signs, Take take) : m_take(std::move(take)) {
        for (int c = 0; c < 256; ++c) m_inside[static_cast<std::size_t>(c)] = in_name(static_cast<char>(c), signs);
    }

    void feed(std::string_view block, std::size_t block_at) {
        std::size_t at = 0;
        while (at < block.size()) {
            if (!m_inside[static_cast<unsigned char>(block[at])]) {
                ++at;
                continue;
            }
            const std::size_t begin = at;
            while (at < block.size() && m_inside[static_cast<unsigned char>(block[at])]) ++at;
            const std::string_view piece = block.substr(begin, at - begin);
            if (begin == 0 && !m_open.empty()) {
                m_open += piece;
            } else {
                finish();
                m_open_at = block_at + begin;
                if (at < block.size()) hand_over(piece, m_open_at);
                else m_open = piece;
            }
            if (at < block.size()) finish();
        }
        if (!block.empty() && !m_inside[static_cast<unsigned char>(block.back())]) finish();
    }

    void finish() {
        if (!m_open.empty()) hand_over(m_open, m_open_at);
        m_open.clear();
    }

private:
    void hand_over(std::string_view word, std::size_t at) {
        // "-moz-box" and "a--": signs belong inside a name, not around it.
        while (!word.empty() && word.front() == '-') {
            word.remove_prefix(1);
            ++at;
        }
        if (word.size() < kShortest || word.size() > kLongest || is_digit(word.front())) return;
        m_take(word, at);
    }

    std::array<bool, 256> m_inside{};
    Take m_take;
    std::string m_open; // a word that reached the end of its block
    std::size_t m_open_at = 0;
};

struct File {
    text::Text text;
    std::string_view signs;
    std::vector<Word> words;
    bool scanning = false;
};

std::map<std::string, File>& files() {
    static std::map<std::string, File> all;
    return all;
}

void scan(const std::string& path) {
    const auto found = files().find(path);
    if (found == files().end()) return;
    const text::Text text = found->second.text;
    platform::in_background([text, signs = found->second.signs] { return words_of(text, signs); },
                            [path, text](std::vector<Word> words) {
                                const auto file = files().find(path);
                                if (file == files().end()) return;
                                file->second.words = std::move(words);
                                file->second.scanning = false;
                                if (!file->second.text.same_copy(text)) remember_words(path, file->second.text);
                            });
}

} // namespace

std::string_view name_signs(const syntax::Language& language) {
    static const std::unordered_set<std::string_view> dashed = {"css", "scss", "less", "sass", "html", "xml", "vue", "svelte",
                                                                "astro", "clojure", "commonlisp", "scheme", "lisp"};
    return dashed.contains(language.id) ? "-" : "";
}

bool in_name(char c, std::string_view signs) {
    const auto byte = static_cast<unsigned char>(c);
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || is_digit(c) || byte == '_' || byte == '$' || byte >= 0x80 ||
           (!signs.empty() && signs.find(c) != std::string_view::npos);
}

text::Position name_start(const text::Text& text, text::Position at, std::string_view signs) {
    const std::string line = text.line(at.line);
    int column = std::min(at.column, static_cast<int>(line.size()));
    while (column > 0 && in_name(line[static_cast<std::size_t>(column) - 1], signs)) --column;
    return {at.line, column};
}

text::Position name_end(const text::Text& text, text::Position at, std::string_view signs) {
    const std::string line = text.line(at.line);
    int column = std::min(at.column, static_cast<int>(line.size()));
    while (column < static_cast<int>(line.size()) && in_name(line[static_cast<std::size_t>(column)], signs)) ++column;
    return {at.line, column};
}

std::uint64_t letters_of(std::string_view word) {
    std::uint64_t out = 0;
    for (const char c : word) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte >= 'a' && byte <= 'z') out |= 1ull << (byte - 'a');
        else if (byte >= 'A' && byte <= 'Z') out |= 1ull << (byte - 'A');
        else if (is_digit(c)) out |= 1ull << (26 + byte - '0');
        else out |= 1ull << (36 + byte % 28);
    }
    return out;
}

std::vector<Word> words_of(const text::Text& text, std::string_view signs) {
    std::unordered_set<std::string, WordHash, std::equal_to<>> seen;
    Cutter cutter(signs, [&seen](std::string_view word, std::size_t) {
        if (seen.size() < kMostPerFile && !seen.contains(word)) seen.emplace(word);
    });
    std::size_t at = 0;
    text.each_block(0, text.size(), [&](std::string_view block) {
        cutter.feed(block, at);
        at += block.size();
    });
    cutter.finish();
    std::vector<Word> out;
    out.reserve(seen.size());
    while (!seen.empty()) {
        Word word{std::move(seen.extract(seen.begin()).value()), 0};
        word.letters = letters_of(word.text);
        out.push_back(std::move(word));
    }
    return out;
}

Nearby words_near(const text::Text& text, text::Position at, std::string_view signs) {
    Nearby out;
    const std::size_t caret = text.offset(at);
    std::size_t from = caret > kNearBytes ? text.line_start(text.line_at(caret - kNearBytes)) : 0;
    // One endless line: begin right there instead, a cut word does no harm.
    if (caret - from > 2 * kNearBytes) from = caret - kNearBytes;
    const std::size_t to = std::min(text.size(), caret + kNearBytes);
    int line = 0;
    std::size_t counted = from;
    const std::string bytes = text.slice(from, to);
    const int caret_line = static_cast<int>(std::count(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(caret - from), '\n'));
    Cutter cutter(signs, [&](std::string_view word, std::size_t word_at) {
        line += static_cast<int>(std::count(bytes.begin() + static_cast<std::ptrdiff_t>(counted - from),
                                            bytes.begin() + static_cast<std::ptrdiff_t>(word_at - from), '\n'));
        counted = word_at;
        if (word_at <= caret && caret <= word_at + word.size()) return;
        const int away = std::abs(line - caret_line);
        const auto known = out.find(word);
        if (known == out.end()) out.emplace(word, away);
        else known->second = std::min(known->second, away);
    });
    cutter.feed(bytes, from);
    cutter.finish();
    return out;
}

void remember_words(const std::string& path, const text::Text& text) {
    File& file = files()[path];
    file.text = text;
    if (file.scanning) return; // the scan that runs starts the next one
    file.scanning = true;
    file.signs = name_signs(syntax::language_for(path));
    // The first time at once. Later there is no hurry, and less for a big file.
    const float wait = file.words.empty() ? 0.0f : 0.4f + static_cast<float>(text.size()) / 4e6f;
    platform::after(wait, [path] { scan(path); });
}

void forget_words(const std::string& path) { files().erase(path); }

std::vector<FoundWord> find_words(std::string_view typed, const std::string& path, std::size_t most) {
    struct Hit {
        int fit;
        const Word* word;
        const std::string* path;
    };
    std::vector<Hit> hits;
    const std::uint64_t needed = letters_of(typed);
    const auto look_into = [&](const std::string& name, const File& file) {
        for (const Word& word : file.words) {
            if ((needed & ~word.letters) != 0 || word.text == typed) continue;
            if (const int points = fit(typed, word.text)) hits.push_back({points, &word, &name});
        }
    };
    const auto own = files().find(path);
    if (own != files().end()) look_into(own->first, own->second);
    for (const auto& [name, file] : files()) {
        if (name != path) look_into(name, file);
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.fit > b.fit; });
    std::vector<FoundWord> out;
    std::unordered_set<std::string_view> taken;
    for (const Hit& hit : hits) {
        if (out.size() == most) break;
        if (taken.insert(hit.word->text).second) out.push_back({hit.word->text, *hit.path});
    }
    return out;
}

} // namespace guoi::complete
