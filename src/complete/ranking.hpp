// Which suggestions are shown, and in which order. Knows nothing about the
// screen or the file: what it needs is handed in.
#pragma once

#include "complete/completer.hpp"
#include "complete/words.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::complete {

// How much one can rely on a suggestion being right at this place.
enum class Trust : std::uint8_t { word, keyword, server };

struct Candidate {
    Item item;
    Trust trust = Trust::word;
    std::string typed;    // what the item would replace, up to the caret
    std::size_t lead = 0; // how much of that stands before the word, such as the dot of ".Symbol"
    std::uint64_t letters = 0;
    bool asked = false; // its source was asked for more...
    bool known = false; // ...and answered
};

struct Row {
    Candidate* candidate = nullptr;
    int fit = 0;
    int away = 0; // how close by it is used, 0 = very close
};

// The two that are compared. Signs before the word that the item replaces too
// are the same in both, so they say nothing about how well it fits.
struct Compared {
    std::string_view typed;
    std::string_view text;
};
[[nodiscard]] Compared compared(const Candidate& candidate);

// Adds the candidates that fit what was typed.
void add_fitting(std::vector<Row>& rows, std::vector<Candidate>& candidates, const Nearby& nearby);
// "__class__" and "__proto__" are names a language keeps for itself. Drops them
// when there are others.
void put_away_inner_names(std::vector<Row>& rows);
// A server knows what is right here; a word it does not name is a guess.
void doubt_words(std::vector<Row>& rows);
// The best rows first, at most `most`. Two that would write the same are one.
void put_in_order(std::vector<Row>& rows, std::size_t most);

// Where `item` is now: the row that writes the same, or the server's "total(…)"
// that took the place of the word "total". -1 when it is gone.
[[nodiscard]] int find_row(const std::vector<Row>& rows, const Item& item);
// Puts that row back at `index`, so that nothing moves under the eye when more
// rows arrive. Returns where it is now, 0 when it is gone.
int hold_in_place(std::vector<Row>& rows, const Item& item, int index);

// What the item writes, before its places are filled in.
[[nodiscard]] const std::string& text_of(const Item& item);
// "cost()" and "Order<T>" are used as "cost" and "Order".
[[nodiscard]] std::string_view name_of(std::string_view label);
// True when taking the item would change nothing.
[[nodiscard]] bool is_whole(const Candidate& candidate);

} // namespace guoi::complete
