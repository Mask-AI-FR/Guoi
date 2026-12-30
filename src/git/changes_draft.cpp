#include "git/changes_draft.hpp"

#include "git/plain_words.hpp"

#include <algorithm>

namespace guoi::git {

namespace {

bool is_empty(const std::string& message) { return message.find_first_not_of(" \t\r\n") == std::string::npos; }

std::string words_for(const Status& status, std::size_t chosen) {
    if (!status.busy.empty() || chosen == 0) return words_for_commit(status.busy);
    if (chosen == status.files.size()) return "Commit " + count(static_cast<int>(chosen), "file", "files");
    return "Commit " + std::to_string(chosen) + " of " + count(static_cast<int>(status.files.size()), "file", "files");
}

enum class Rule { somebody_chooses, goes_in, stays_out };

Rule rule_for(const Status& status, const FileChange& change) {
    if (status.busy.empty()) return Rule::somebody_chooses;
    if (change.prepared) return Rule::goes_in;
    if (status.busy != "rebase") return Rule::somebody_chooses;
    return change.what == What::added ? Rule::stays_out : Rule::goes_in;
}

} // namespace

std::string words_for_commit(const std::string& busy) {
    if (busy == "merge") return "Finish the merge";
    if (busy == "rebase") return "Go on";
    return busy.empty() ? "Commit" : "Finish";
}

void forget_gone_files(Draft& draft, const Status& status) {
    if (draft.left_out.empty()) return;
    std::set<std::string> there;
    for (const FileChange& change : status.files) {
        if (draft.left_out.contains(change.path)) there.insert(change.path);
    }
    draft.left_out = std::move(there);
}

bool can_choose(const Status& status, const FileChange& change) { return rule_for(status, change) == Rule::somebody_chooses; }

bool is_chosen(const Draft& draft, const Status& status, const FileChange& change) {
    const Rule rule = rule_for(status, change);
    return rule == Rule::somebody_chooses ? !draft.left_out.contains(change.path) : rule == Rule::goes_in;
}

std::vector<std::string> chosen_files(const Draft& draft, const Status& status) {
    std::vector<std::string> out;
    for (const FileChange& change : status.files) {
        if (is_chosen(draft, status, change)) out.push_back(change.path);
    }
    return out;
}

CommitButton commit_button(const Draft& draft, const Status& status, bool working) {
    const std::size_t chosen = chosen_files(draft, status).size();
    CommitButton out{.words = words_for(status, chosen)};
    if (working) {
        out.tip = "Git is still working";
        return out;
    }
    // Going on with a rebase uses the messages the commits already have.
    const bool needs_message = status.busy != "rebase";
    if (needs_message && is_empty(draft.message)) out.tip = "Write what you changed first";
    else if (chosen == 0 && status.busy.empty()) out.tip = "Choose at least one file first";
    else out = {out.words, true, "Ctrl Enter"};
    return out;
}

} // namespace guoi::git
