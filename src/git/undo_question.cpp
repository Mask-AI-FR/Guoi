#include "git/undo_question.hpp"

#include "git/plain_words.hpp"
#include "look/widgets.hpp"

#include <utility>

namespace guoi::git {

namespace {

void undo(const std::shared_ptr<Repository>& repository, const std::string& path) {
    repository->undo_changes(path, [](const Outcome& outcome) { look::say(outcome.words, !outcome.good); });
}

} // namespace

void ask_to_undo(const std::shared_ptr<Repository>& repository, const FileChange& change) {
    // Bringing a deleted file back takes nothing away, so there is nothing to ask.
    // A project of its own is never touched from here; the answer says so.
    if (change.what == What::deleted || change.own_project) {
        undo(repository, change.path);
        return;
    }
    const std::string name = file_name(change.path);
    const bool fresh = change.what == What::added;
    look::Question question;
    question.title = fresh ? "Move " + name + " to the trash?" : "Undo your changes in " + name + "?";
    question.body = fresh ? "It is new, so there is no older version to go back to. You can take it back from the trash."
                          : "The file goes back to your last commit. Your version goes to the trash, where you can find it again.";
    look::Button go{.words = fresh ? "Move to the trash" : "Undo changes", .main = true};
    go.click = [repository, path = change.path] { undo(repository, path); };
    question.answers = {{.words = "Cancel"}, std::move(go)};
    look::ask(std::move(question));
}

} // namespace guoi::git
