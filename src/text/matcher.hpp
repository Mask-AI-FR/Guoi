// Finds words or a pattern (a regular expression) in a text, and works out what
// a match becomes. Knows nothing about files: whoever searches one text or many
// uses this, so that both find the same.
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::text {

struct SearchFor {
    std::string words;
    bool match_case = false;
    bool whole_word = false;
    bool pattern = false; // a regular expression

    friend bool operator==(const SearchFor&, const SearchFor&) = default;
};

struct Match {
    std::size_t start = 0; // bytes
    std::size_t end = 0;
    // The whole match first, then what each pair of brackets of a pattern caught.
    std::vector<std::string_view> groups;
};

// Not for two threads at once: every thread makes its own.
class Matcher {
public:
    explicit Matcher(const SearchFor& wanted);
    ~Matcher();
    Matcher(Matcher&&) noexcept;
    Matcher& operator=(Matcher&&) noexcept;

    // Why this pattern cannot be used, in words for the screen. Empty when it can.
    [[nodiscard]] const std::string& trouble() const;

    // `too_hard`: trying everything the pattern allows would take for ever.
    enum class End { done, stopped, too_hard };
    // Calls `found` for every match, first to last, until it says false. The text
    // is valid UTF-8 with '\n' between the lines. A pattern stays inside one line
    // unless it asks for a line break itself, so "\s+$" never eats empty lines.
    // Another thread can end it with `stop`.
    End each(std::string_view text, const std::function<bool(const Match&)>& found, const std::atomic<bool>* stop = nullptr);

private:
    struct Tools;
    std::unique_ptr<Tools> m_tools;
};

// What a match of a pattern becomes: "$1" is what the first brackets caught, "$&"
// or "$0" the whole match, "$$" a dollar, "\n" a line break, "\t" a tab, "\\" one
// backslash. Everything else stays as it was typed.
[[nodiscard]] std::string fill_in(std::string_view replacement, const std::vector<std::string_view>& groups);

} // namespace guoi::text
