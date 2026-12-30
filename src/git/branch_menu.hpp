// The menu behind the branch name in the status bar: go to another branch, make
// a new one, push, pull.
#pragma once

#include "git/repository.hpp"
#include "look/widgets.hpp"

#include <functional>
#include <string>
#include <vector>

namespace guoi::git {

// What the menu asks the window for. Each may be empty.
struct BranchHooks {
    // Brings the list of changes on screen: Git does not go to another branch
    // when changes would be lost, and then they have to be committed first.
    // Without it only the words say so.
    std::function<void()> show_changes;
    // Lets somebody choose from a long list by typing a part of the name.
    // Without it all branches stand in a second menu.
    std::function<void(const std::string& title, std::vector<look::MenuItem> branches)> choose;
    // The name of the project, when the folder holds several: "main" alone
    // would not say whose branches these are.
    std::string project;
};

// Opens at a place in the window. Questions and answers appear over the window.
void open_branch_menu(const std::shared_ptr<Repository>& repository, float x, float y, BranchHooks hooks);
void open_branch_menu(const std::shared_ptr<Repository>& repository, float x, float y, std::function<void()> show_changes = {});

} // namespace guoi::git
