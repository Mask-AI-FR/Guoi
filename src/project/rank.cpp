#include "project/rank.hpp"

#include "project/fit.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace guoi::project {

namespace {

// How a word stands to the file name decides first, the letters only then.
constexpr int kStep = 100'000;
// For a file opened a moment ago; less for each one after it.
constexpr int kRecent = 150;
constexpr int kLessRecent = 4;
// From here on (for each letter) the letters stand together, or start words.
// Letters scattered over a name mean less than a folder of that name.
constexpr int kGood = 110;
// Nobody types more. A whole text may be pasted by mistake.
constexpr std::size_t kMostWords = 30;

struct Word {
    Fit fit;
    std::uint64_t letters = 0;
    std::size_t in_folder = 0; // how many letters the path of the current folder has, in order
    int most = 0;              // points the current file can get for it
};

struct Hit {
    int score = 0;
    std::uint32_t length = 0; // of the whole path
    std::uint32_t folder = 0;
    std::uint32_t file = 0;
};

bool better(const Hit& a, const Hit& b) {
    if (a.score != b.score) return a.score > b.score;
    if (a.length != b.length) return a.length < b.length;
    return a.folder != b.folder ? a.folder < b.folder : a.file < b.file;
}

// "app.py:12:4" asks for a line in app.py. The window knows what to do with it.
std::string_view without_line(std::string_view typed) {
    for (int i = 0; i < 2; ++i) {
        const std::size_t end = typed.find_last_not_of("0123456789");
        if (end == std::string_view::npos || typed[end] != ':') break;
        typed = typed.substr(0, end);
    }
    return typed;
}

std::vector<Word> words_of(std::string_view typed) {
    std::vector<Word> words;
    typed = without_line(typed);
    while (!typed.empty() && words.size() < kMostWords) {
        const std::size_t space = std::min(typed.find(' '), typed.size());
        const std::string_view word = typed.substr(0, space);
        if (Fit fit(word); fit.count() > 0) words.push_back({std::move(fit), Catalog::letters_of(word), 0});
        typed.remove_prefix(std::min(space + 1, typed.size()));
    }
    return words;
}

class Ranking {
public:
    Ranking(const Catalog::Folders& folders, const Question& question)
        : m_folders(folders), m_words(words_of(question.typed)), m_most(static_cast<std::size_t>(question.most)) {
        for (const std::string& path : question.recent) m_recent.emplace(path, static_cast<int>(m_recent.size()));
    }

    [[nodiscard]] bool asks_nothing() const { return m_words.empty(); }

    void look_at(std::uint32_t folder_number) {
        const Catalog::Folder& folder = *m_folders[folder_number];
        for (Word& word : m_words) word.in_folder = word.fit.reach(folder.path);
        for (std::uint32_t file = 0; file < folder.count(); ++file) {
            const int score = score_of_all(folder, file);
            if (score == Fit::kNone) continue;
            const auto length = static_cast<std::uint32_t>(folder.path.size() + folder.name(file).size());
            m_hits.push_back({score, length, folder_number, file});
            raise_needed(score);
        }
    }

    [[nodiscard]] std::vector<Index::Found> best() {
        lift_recent();
        const std::size_t count = std::min(m_most, m_hits.size());
        std::partial_sort(m_hits.begin(), m_hits.begin() + static_cast<std::ptrdiff_t>(count), m_hits.end(), better);
        std::vector<Index::Found> out;
        out.reserve(count);
        for (std::size_t i = 0; i < count; ++i) out.push_back(found(m_hits[i]));
        return out;
    }

private:
    // What the file can get for all words at best, by a quick look at its name.
    // kNone when a letter is missing.
    [[nodiscard]] int most_of_all(const Catalog::Folder& folder, std::uint32_t file) {
        const std::uint64_t letters = folder.letters[file];
        int most = 0;
        for (Word& word : m_words) {
            if (((letters | folder.path_letters) & word.letters) != word.letters) return Fit::kNone;
            const int step = static_cast<int>(word.fit.whole(folder.name(file))) + ((letters & word.letters) == word.letters ? 1 : 0);
            word.most = step * kStep + Fit::kMostForLetter * word.fit.count();
            most += word.most;
        }
        return most;
    }

    // kNone when a word is not there, or when the file cannot be one of the best.
    [[nodiscard]] int score_of_all(const Catalog::Folder& folder, std::uint32_t file) {
        int possible = most_of_all(folder, file);
        if (possible == Fit::kNone || possible < m_needed) return Fit::kNone;
        int score = 0;
        for (Word& word : m_words) {
            possible -= word.most; // what the words after this one can add
            const int one = score_of(word, folder, file, m_needed - score - possible);
            if (one == Fit::kNone) return Fit::kNone;
            score += one;
        }
        return score;
    }

    // Less than `needed` is as good as nothing.
    [[nodiscard]] int score_of(Word& word, const Catalog::Folder& folder, std::uint32_t file, int needed) {
        const std::uint64_t letters = folder.letters[file];
        const std::string_view name = folder.name(file);
        const auto wanted = static_cast<std::size_t>(word.fit.count());
        if ((letters & word.letters) == word.letters && word.fit.reach(name) == wanted) {
            const int step = static_cast<int>(word.fit.whole(name)) + 1;
            const int score = word.fit.score(name);
            if (step > 1) return step * kStep + score;
            return score >= kGood * word.fit.count() ? kStep + score : std::max(score, in_path(word, folder, file, needed));
        }
        return in_path(word, folder, file, needed);
    }

    // Looking at whole paths takes most of the time. With enough good names, a
    // file that only its folders would bring in cannot win any more.
    [[nodiscard]] int in_path(Word& word, const Catalog::Folder& folder, std::uint32_t file, int needed) {
        const std::string_view name = folder.name(file);
        const int steps = static_cast<int>(word.fit.whole(name)) * kStep;
        if (steps + Fit::kMostForLetter * word.fit.count() < needed) return Fit::kNone;
        if (word.fit.reach(name, word.in_folder) < static_cast<std::size_t>(word.fit.count())) return Fit::kNone;
        m_path = folder.path;
        m_path += name;
        const int score = word.fit.score(m_path);
        return score == Fit::kNone ? Fit::kNone : steps + score;
    }

    // The file opened last may still go up by kRecent, so it needs less.
    void raise_needed(int score) {
        if (m_best.size() == m_most && score <= m_best.top()) return;
        m_best.push(score);
        if (m_best.size() > m_most) m_best.pop();
        if (m_best.size() == m_most) m_needed = m_best.top() - kRecent;
    }

    void lift_recent() {
        if (m_recent.empty()) return;
        for (Hit& hit : m_hits) {
            m_path = m_folders[hit.folder]->path;
            m_path += m_folders[hit.folder]->name(hit.file);
            if (const auto known = m_recent.find(m_path); known != m_recent.end()) {
                hit.score += std::max(kRecent - kLessRecent * known->second, 0);
            }
        }
    }

    [[nodiscard]] Index::Found found(const Hit& hit) {
        const Catalog::Folder& folder = *m_folders[hit.folder];
        Index::Found out;
        out.shown = folder.path + std::string(folder.name(hit.file));
        out.score = hit.score;
        for (Word& word : m_words) {
            const std::vector<int> places = places_of(word, folder, hit.file, out.shown);
            out.places.insert(out.places.end(), places.begin(), places.end());
        }
        std::sort(out.places.begin(), out.places.end());
        out.places.erase(std::unique(out.places.begin(), out.places.end()), out.places.end());
        return out;
    }

    // Marks the letters where they counted: in the name when they are there.
    [[nodiscard]] std::vector<int> places_of(Word& word, const Catalog::Folder& folder, std::uint32_t file, const std::string& path) {
        const std::string_view name = folder.name(file);
        const int in_name = word.fit.score(name);
        if (in_name == Fit::kNone || (in_name < kGood * word.fit.count() && word.fit.whole(name) == Fit::Whole::no && word.fit.score(path) > in_name)) {
            return word.fit.places(path);
        }
        std::vector<int> places = word.fit.places(name);
        for (int& place : places) place += static_cast<int>(folder.path.size());
        return places;
    }

    const Catalog::Folders& m_folders;
    std::vector<Word> m_words;
    const std::size_t m_most;
    std::unordered_map<std::string, int> m_recent; // 0 for the last one
    std::vector<Hit> m_hits;
    std::priority_queue<int, std::vector<int>, std::greater<>> m_best; // the scores of the best so far
    int m_needed = std::numeric_limits<int>::min() / 2;                // to be one of them
    std::string m_path;
};

bool holds(const Catalog::Folder& folder, std::string_view name) {
    for (std::size_t i = 0; i < folder.count(); ++i) {
        if (folder.name(i) == name) return true;
    }
    return false;
}

// Without letters: what was opened last, then the files nearest to the top.
std::vector<Index::Found> first_files(const Catalog::Folders& folders, const Question& question) {
    const auto most = static_cast<std::size_t>(std::max(question.most, 0));
    std::vector<Index::Found> out;
    std::unordered_set<std::string> taken;
    std::unordered_map<std::string_view, const Catalog::Folder*> by_path;
    std::vector<std::pair<std::ptrdiff_t, const Catalog::Folder*>> by_depth;
    for (const auto& folder : folders) {
        by_path[folder->path] = folder.get();
        by_depth.emplace_back(std::count(folder->path.begin(), folder->path.end(), '/'), folder.get());
    }
    std::stable_sort(by_depth.begin(), by_depth.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const std::string& path : question.recent) {
        const std::size_t name = path.rfind('/') + 1;
        const auto folder = by_path.find(std::string_view(path).substr(0, name));
        const bool there = folder != by_path.end() && holds(*folder->second, std::string_view(path).substr(name));
        if (there && out.size() < most && taken.insert(path).second) out.push_back({{}, path, {}, 0});
    }
    for (const auto& [depth, folder] : by_depth) {
        for (std::size_t i = 0; i < folder->count() && out.size() < most; ++i) {
            std::string path = folder->path + std::string(folder->name(i));
            if (!taken.contains(path)) out.push_back({{}, std::move(path), {}, 0});
        }
    }
    return out;
}

} // namespace

std::vector<Index::Found> best_files(const Catalog::Folders& folders, const Question& question, const std::function<bool()>& given_up) {
    if (question.most <= 0) return {};
    Ranking ranking(folders, question);
    if (ranking.asks_nothing()) return first_files(folders, question);
    for (std::uint32_t i = 0; i < folders.size(); ++i) {
        if (given_up()) return {};
        ranking.look_at(i);
    }
    return ranking.best();
}

} // namespace guoi::project
