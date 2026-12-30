// Explanations and problems as they are drawn in a card. It decides nothing.
#pragma once

#include "editor/view.hpp"
#include "lsp/passages.hpp"
#include "lsp/servers.hpp"

#include <bamboo/core/app.hpp>

#include <vector>

namespace guoi::lsp {

// What the pointer or the caret is on.
struct Explained {
    std::vector<editor::Mark> problems;
    std::vector<Passage> passages;
    [[nodiscard]] bool empty() const { return problems.empty() && passages.empty(); }
};

// Wide enough for its longest line, up to a limit.
[[nodiscard]] float width_of(const Explained& explained);
[[nodiscard]] bamboo::Element draw_explained(bamboo::Ui& ui, const Explained& explained);

// The arguments of a call, the one at the caret brighter.
struct Arguments {
    Signature signature;
    std::vector<Passage> passages; // about them, short
};
[[nodiscard]] float width_of(const Arguments& arguments);
[[nodiscard]] bamboo::Element draw_arguments(bamboo::Ui& ui, const Arguments& arguments);

} // namespace guoi::lsp
