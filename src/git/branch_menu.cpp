#include "git/branch_menu.hpp"

#include "git/branch_question.hpp"
#include "git/next_step.hpp"
#include "git/plain_words.hpp"
#include "look/widgets.hpp"

#include <algorithm>
#include <utility>

namespace guoi::git {

namespace {

constexpr std::size_t kAtOnce = 10; // branches; the others are one click away

struct Asked {
    std::shared_ptr<Repository> repository;
    float x = 0;
    float y = 0;
    BranchHooks hooks;
};

using Items = std::vector<look::MenuItem>;

Repository::Answer say_it(const Asked& asked) {
    return [asked](const Outcome& outcome) { say_outcome(asked.repository, outcome, asked.hooks.show_changes); };
}

look::MenuItem here(const Asked& asked) {
    const Status& status = asked.repository->status();
    // Without a branch the name is a commit. Both are only shown, not pressed.
    const std::string words = status.in_branch ? printable(status.branch) : "At commit " + status.branch + ", in no branch";
    const std::string& project = asked.hooks.project;
    return {.words = words, .shortcut = project.empty() ? std::string() : "in " + printable(project), .run = [] {}, .on = true};
}

void add_server(Items& items, const Asked& asked) {
    const Status& status = asked.repository->status();
    if (status.remote.empty() || !status.in_branch) return;
    const bool never_pushed = status.upstream.empty();
    look::MenuItem push{.words = "Push", .icon = "ArrowUpload", .enabled = never_pushed || status.ahead > 0};
    push.shortcut = never_pushed ? "not on " + status.place + " yet" : status.ahead > 0 ? count(status.ahead, "commit", "commits") : "nothing new";
    push.run = [asked] { asked.repository->push(say_it(asked)); };
    items.push_back(std::move(push));
    // How many there are is known only since the last time somebody asked.
    look::MenuItem pull{.words = "Get new commits", .icon = "ArrowDownload", .enabled = !never_pushed};
    if (status.behind > 0) pull.shortcut = std::to_string(status.behind) + " new";
    pull.run = [asked] { asked.repository->pull(say_it(asked)); };
    items.push_back(std::move(pull));
}

look::MenuItem to_branch(const Asked& asked, const Branch& branch) {
    const Status& status = asked.repository->status();
    look::MenuItem item{.words = printable(branch.name)};
    if (!branch.remote.empty()) item.shortcut = "on " + (branch.remote == status.remote ? status.place : printable(branch.remote));
    item.run = [asked, name = branch.name] { asked.repository->switch_to(name, say_it(asked)); };
    return item;
}

void open_all(const Asked& asked, const std::vector<Branch>& others) {
    Items items;
    for (const Branch& branch : others) items.push_back(to_branch(asked, branch));
    if (asked.hooks.choose) return asked.hooks.choose("Go to a branch", std::move(items));
    look::open_menu(asked.x, asked.y, std::move(items));
}

void open_with(const Asked& asked, std::vector<Branch> others) {
    const Status& status = asked.repository->status();
    std::erase_if(others, [&status](const Branch& branch) { return status.in_branch && branch.name == status.branch; });
    Items items = {here(asked)};
    add_server(items, asked);
    if (!others.empty()) items.push_back({});
    for (std::size_t i = 0; i < std::min(others.size(), kAtOnce); ++i) items.push_back(to_branch(asked, others[i]));
    const std::string all = "All " + std::to_string(others.size()) + " branches";
    if (others.size() > kAtOnce) items.push_back({.words = all, .icon = "More", .run = [asked, others] { open_all(asked, others); }});
    items.push_back({});
    items.push_back({.words = "New branch", .icon = "Add", .run = [asked] { ask_for_branch(asked.repository, say_it(asked)); }});
    look::open_menu(asked.x, asked.y, std::move(items));
}

} // namespace

void open_branch_menu(const std::shared_ptr<Repository>& repository, float x, float y, std::function<void()> show_changes) {
    open_branch_menu(repository, x, y, BranchHooks{.show_changes = std::move(show_changes), .choose = {}, .project = {}});
}

void open_branch_menu(const std::shared_ptr<Repository>& repository, float x, float y, BranchHooks hooks) {
    if (!repository) return;
    const Status& status = repository->status();
    // Nobody can say which branches there are. Whoever asks for them hears why.
    if (!status.known && !status.problem.empty()) return look::say(status.problem, true);
    if (!status.known) return;
    const Asked asked{repository, x, y, std::move(hooks)};
    repository->all_branches([asked](std::vector<Branch> all) {
        // Something else was opened while Git was slow: the menu comes too late.
        if (!look::overlay_open()) open_with(asked, std::move(all));
    });
}

} // namespace guoi::git
