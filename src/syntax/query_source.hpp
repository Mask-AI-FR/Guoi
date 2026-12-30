// Finds the pieces of a .scm file, without knowing what they mean.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::syntax {

// Where each pattern starts and ends: one "( ... )", "[ ... ]" or text, with
// the names behind it. Comments between them belong to none.
[[nodiscard]] std::vector<std::pair<std::size_t, std::size_t>> patterns_of(std::string_view source);

// The pattern that holds the byte `at`, or the next one behind it.
[[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> pattern_around(std::string_view source, std::size_t at);

// Some names of a grammar stand for a group of nodes, such as "type" for all
// kinds of types. tree-sitter 0.25.10 forgets to look at that name when it
// comes first and has something inside: "(type (name) @type)" then finds every
// name in the file. Written as "(_ (type (name) @type))" it does look.
[[nodiscard]] std::string with_groups_checked(std::string_view source, const std::function<bool(std::string_view)>& is_group);

} // namespace guoi::syntax
