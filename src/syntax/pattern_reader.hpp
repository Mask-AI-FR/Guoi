// Reads the two ways patterns are written into one form for Pattern.
#pragma once

#include "syntax/pattern.hpp"

#include <optional>
#include <string_view>
#include <vector>

namespace guoi::syntax {

struct PatternPart {
    enum class Kind { byte, sequence, choice, repeat, start, end, edge, no_edge };
    Kind kind = Kind::sequence;
    Pattern::Bytes bytes;
    std::vector<PatternPart> parts;
    int least = 0;
    int most = -1; // -1: as often as wanted
};

[[nodiscard]] std::optional<PatternPart> read_regular(std::string_view source);
[[nodiscard]] std::optional<PatternPart> read_lua(std::string_view source);

} // namespace guoi::syntax
