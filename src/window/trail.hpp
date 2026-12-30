// Where one has been, to go back there and forward again.
#pragma once

#include "text/text.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

struct Spot {
    std::string path;
    text::Position at;
};

class Trail {
public:
    // Before a jump: where one is now. What was ahead is forgotten.
    void leave(const Spot& from);
    // `now` is remembered, so going the other way leads here again.
    [[nodiscard]] std::optional<Spot> back(const Spot& now);
    [[nodiscard]] std::optional<Spot> forward(const Spot& now);
    [[nodiscard]] bool can_go_back() const { return !m_behind.empty(); }
    [[nodiscard]] bool can_go_forward() const { return !m_ahead.empty(); }

private:
    std::vector<Spot> m_behind;
    std::vector<Spot> m_ahead;
};

} // namespace guoi::window
