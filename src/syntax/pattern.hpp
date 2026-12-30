// A small matcher for the patterns inside colour questions, such as
// "^[A-Z][A-Z_0-9]+$". It looks at every sign of the text once, so no pattern
// can make it run for ever, whatever the text.
#pragma once

#include <bitset>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace guoi::syntax {

class Pattern {
public:
    // Regular expressions as tree-sitter's own tools read them. Nothing when
    // the pattern uses something this matcher does not know.
    [[nodiscard]] static std::optional<Pattern> regular(std::string_view source);
    // The patterns of the Lua language, which many questions are written with.
    [[nodiscard]] static std::optional<Pattern> lua(std::string_view source);

    // True when some part of the text fits.
    [[nodiscard]] bool fits(std::string_view text) const;

    using Bytes = std::bitset<256>;
    enum class Step : std::uint8_t { byte, jump, split, start, end, edge, no_edge, done };
    struct Order {
        Step step = Step::done;
        int to = 0;    // where jump and split go; the set of bytes for byte
        int other = 0; // the second way of split
    };

private:
    std::vector<Order> m_orders;
    std::vector<Bytes> m_sets;
    friend class PatternWriter;
};

} // namespace guoi::syntax
