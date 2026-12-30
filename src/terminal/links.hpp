// Addresses and files among the words of a terminal: what Ctrl and a click open.
#pragma once

#include "terminal/selection.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::terminal {

struct Link {
    std::string address; // "https://..."; empty for a file
    std::string file;    // as it was written, which says nothing about whether it is there
    int line = 0;        // counted from 1; 0: nobody said
    int column = 0;
    friend bool operator==(const Link&, const Link&) = default;
};

struct FoundLink {
    Link link;
    std::size_t from = 0; // bytes
    std::size_t to = 0;
};
// The one that the byte at `at` belongs to.
[[nodiscard]] std::optional<FoundLink> link_in(std::string_view text, std::size_t at);

struct PlacedLink {
    Link link;
    Range range;
    friend bool operator==(const PlacedLink&, const PlacedLink&) = default;
};
[[nodiscard]] std::optional<PlacedLink> link_at(const Screen& screen, Place place);

// The whole path of a file that is there, looked for in `folders` one after
// the other. Empty when there is none. Reads the disk.
[[nodiscard]] std::string find_file(std::string_view written, const std::vector<std::string>& folders);

} // namespace guoi::terminal
