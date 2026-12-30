// The button that goes with an answer: what would help next.
#pragma once

#include "git/repository.hpp"

#include <functional>
#include <memory>
#include <string>

namespace guoi::git {

struct Step {
    std::string words; // empty: there is nothing to offer
    std::function<void()> run;
};

// `answer` gets what comes of the step. `show_changes` leads to the side bar
// where one commits; without it that step is left out.
[[nodiscard]] Step next_step(const std::shared_ptr<Repository>& repository, Next next, Repository::Answer answer, std::function<void()> show_changes);

// Shows an answer at the bottom of the window, with its button.
void say_outcome(const std::shared_ptr<Repository>& repository, const Outcome& outcome, const std::function<void()>& show_changes);

} // namespace guoi::git
