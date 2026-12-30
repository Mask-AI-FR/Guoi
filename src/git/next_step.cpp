#include "git/next_step.hpp"

#include "git/branch_question.hpp"
#include "look/widgets.hpp"

#include <utility>

namespace guoi::git {

Step next_step(const std::shared_ptr<Repository>& repository, Next next, Repository::Answer answer, std::function<void()> show_changes) {
    switch (next) {
    case Next::pull: return {"Get new commits", [repository, answer = std::move(answer)] { repository->pull(answer); }};
    case Next::push_as_new: return {"Push as new branch", [repository, answer = std::move(answer)] { repository->push_as_new(answer); }};
    case Next::make_branch: return {"New branch", [repository, answer = std::move(answer)] { ask_for_branch(repository, answer); }};
    case Next::commit: return show_changes ? Step{"Show changes", std::move(show_changes)} : Step{};
    case Next::none: break;
    }
    return {};
}

void say_outcome(const std::shared_ptr<Repository>& repository, const Outcome& outcome, const std::function<void()>& show_changes) {
    const auto say_next = [repository, show_changes](const Outcome& later) { say_outcome(repository, later, show_changes); };
    Step step = next_step(repository, outcome.next, say_next, show_changes);
    if (step.words.empty()) look::say(outcome.words, !outcome.good);
    else look::say_with_action(outcome.words, !outcome.good, step.words, std::move(step.run));
}

} // namespace guoi::git
