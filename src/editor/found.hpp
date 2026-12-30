// Searching one text: every place of some words or of a pattern, and what the
// text becomes when all of them are replaced. Slow in a big text, so these run
// on a helper thread there, and stop when nobody waits for them any more.
#pragma once

#include "editor/edited.hpp"
#include "text/matcher.hpp"
#include "text/text.hpp"

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::editor {

struct Found {
    std::size_t from = 0; // bytes
    std::size_t to = 0;
    friend bool operator==(const Found&, const Found&) = default;
};

struct Places {
    std::vector<Found> list; // in the order of the text
    bool more = false;       // there are more than kMostPlaces
    std::string trouble;     // why nothing can be found, in words for the screen
};

struct Replaced {
    Edited text;
    std::size_t count = 0;
    bool more = false;
    std::string trouble; // then nothing is replaced: half of them would be worse than none
};

// "e" in the biggest files. Nobody looks at a millionth place, and what is kept
// for each has to move along with every key.
inline constexpr std::size_t kMostPlaces = 1'000'000;

using Stop = std::shared_ptr<std::atomic<bool>>;

[[nodiscard]] Places places_of(const text::Text& text, const text::SearchFor& wanted, const Stop& stop = {});
[[nodiscard]] Replaced replaced_all(const text::Text& text, const text::SearchFor& wanted, const std::string& with, const Stop& stop = {});
// What one of these places becomes. Nothing when it is no such place any more.
[[nodiscard]] std::optional<std::string> replacement_at(const text::Text& text, const text::SearchFor& wanted, const std::string& with, const Found& place);

} // namespace guoi::editor
