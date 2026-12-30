#include "git/branch_question.hpp"

#include "git/work.hpp"
#include "look/widgets.hpp"

#include <utility>

namespace guoi::git {

void ask_for_branch(const std::shared_ptr<Repository>& repository, Repository::Answer answer) {
    look::Question question;
    question.title = "New branch";
    question.body = "A branch is a line of work of its own. It starts from where you are now, and your changes come along.";
    question.wants_text = true;
    question.hint = "new-cake-page";
    question.check = [](const std::string& typed) { return branch_name_from(typed).empty() ? std::string("Write a name first") : std::string(); };
    look::Button make{.words = "Make branch", .main = true};
    make.click = [repository, answer = std::move(answer)] { repository->create_branch(look::answer_text(), answer); };
    question.answers = {{.words = "Cancel"}, std::move(make)};
    look::ask(std::move(question));
}

} // namespace guoi::git
