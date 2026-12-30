// The places of a text its parser could make nothing of: a dialect it does not
// know, or a line somebody is still typing. And those nested so deep that the
// search for colours does not go there.
#pragma once

#include <tree_sitter/api.h>

#include <cstddef>
#include <vector>

namespace guoi::syntax {

struct Unread {
    std::size_t from = 0;
    std::size_t to = 0;
    bool is_one_piece = false; // the parser saw where it begins and ends, but had no use for it
};

// In order. Only the places that touch the bytes from `from` to before `to`.
[[nodiscard]] std::vector<Unread> unread(TSNode root, std::size_t from, std::size_t to);

} // namespace guoi::syntax
