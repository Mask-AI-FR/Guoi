// The words of texts: which one is being typed, which are close by, and which
// ones the open files hold.
#pragma once

#include "syntax/language.hpp"
#include "text/text.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace guoi::complete {

// Signs that are part of a name in this language, besides letters, digits, '_'
// and '$': the '-' of "background-color".
[[nodiscard]] std::string_view name_signs(const syntax::Language& language);
[[nodiscard]] bool in_name(char c, std::string_view signs);

// Where the name that ends at `at` begins. `at` itself when there is none.
[[nodiscard]] text::Position name_start(const text::Text& text, text::Position at, std::string_view signs);
[[nodiscard]] text::Position name_end(const text::Text& text, text::Position at, std::string_view signs);

// The letters of a word as bits, whatever their order and case. A word that
// lacks a typed letter is skipped without looking at it.
[[nodiscard]] std::uint64_t letters_of(std::string_view word);

struct Word {
    std::string text;
    std::uint64_t letters = 0;
};

// Every word of a text once. Slow for a big text: helper threads only.
[[nodiscard]] std::vector<Word> words_of(const text::Text& text, std::string_view signs);

struct WordHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view word) const { return std::hash<std::string_view>{}(word); }
};

// The words around a place and how many lines away the closest one is. The word
// at the place itself does not count. Looks only so far that it costs no time.
using Nearby = std::unordered_map<std::string, int, WordHash, std::equal_to<>>;
[[nodiscard]] Nearby words_near(const text::Text& text, text::Position at, std::string_view signs);

struct FoundWord {
    std::string text;
    std::string path; // one of the files that hold it
};
// The remembered words that fit best, at most `most`, in no order.
[[nodiscard]] std::vector<FoundWord> find_words(std::string_view typed, const std::string& path, std::size_t most);

} // namespace guoi::complete
