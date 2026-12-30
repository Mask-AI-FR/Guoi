// How well a few typed letters fit a name or a path. They must come in the same
// order, with anything between them: "appt" fits "App.tsx". Letters at the start
// of a word and letters next to each other are worth the most.
#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace guoi::project {

class Fit {
public:
    // Big letters and accents make no difference.
    explicit Fit(std::string_view typed);

    [[nodiscard]] int count() const { return static_cast<int>(m_wanted.size()); }

    // How many of the letters come in `text` in order, when the first `from` of
    // them were found before it. A quick look that leaves most files out.
    [[nodiscard]] std::size_t reach(std::string_view text, std::size_t from = 0) const;

    static constexpr int kNone = -1'000'000;
    static constexpr int kMostForLetter = 200;
    // kNone when the letters are not there.
    [[nodiscard]] int score(std::string_view text);
    // The bytes of `text` that belong to the letters, for marking them. Empty
    // when they do not fit.
    [[nodiscard]] std::vector<int> places(std::string_view text);

    // How the letters (after their last slash) stand to a file name: "app" is
    // the start of "apple.ts", the stem of "App.tsx" and all of "app".
    enum class Whole { no, start, stem, name };
    [[nodiscard]] Whole whole(std::string_view name) const;

private:
    struct Letter {
        char32_t letter = 0;
        int worth = 0; // of a find that starts here
        int byte = 0;
        int bytes = 0;
    };
    // For one wanted letter and every place in the text: the best score when it
    // sits exactly there, and when it sits there or before.
    struct Row {
        std::vector<int> here;
        std::vector<int> best;
    };
    // Reads the part of a text that can matter. False when a letter is missing.
    [[nodiscard]] bool read(std::string_view text);
    void fill(Row& row, const Row* above, std::size_t wanted);
    // Where in `m_text` the letters sit, the last one first. All rows are filled.
    [[nodiscard]] std::vector<std::size_t> best_places() const;

    std::vector<char32_t> m_wanted;
    std::size_t m_name_from = 0; // the first wanted letter after the last slash
    std::vector<Letter> m_text;
    int m_skipped = 0; // letters of the text in front of the first possible one
    std::vector<Row> m_rows;
};

} // namespace guoi::project
