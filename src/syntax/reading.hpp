// One round of work on a helper thread: read the newest text, then paint the
// lines people look at, then the others. Results go to the window as soon as
// they are there.
#pragma once

#include "syntax/reader.hpp"
#include "syntax/syntax.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace guoi::syntax {

// What both threads may touch while a round runs.
struct Shared {
    std::atomic<bool> gone{false};       // the file was closed
    std::atomic<bool> newer{false};      // somebody typed: the next round knows better
    std::atomic<int> asked_first{0};     // lines on the screen that have no colours yet
    std::atomic<int> asked_last{0};
};

struct Round {
    text::Text text;
    std::vector<text::Change> changes; // since the last round
    bool fresh = false;                // a whole new text instead
    LineSet todo;                      // lines to paint in any case
    int centre = 0;                    // the line people look at
    bool outline = false;              // look for folds and functions too
};

// Up to this size every line is painted. In bigger files only what is near the
// screen, the rest when somebody goes there.
inline constexpr int kWholeFile = 20'000;
inline constexpr int kNear = 400;

struct Results {
    std::function<void(Tree)> tree;
    std::function<void(std::vector<Rows>)> rows;
    std::function<void(LineSet)> forget; // painted long ago and out of date
    std::function<void(Outline)> outline;
};

// What a round had to leave to the next one, because somebody typed.
struct Left {
    LineSet todo;
    bool outline = false;
};

[[nodiscard]] Left run(Round round, Reader& reader, Shared& shared, const Results& results);

} // namespace guoi::syntax
