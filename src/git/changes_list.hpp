// The changed files, one row each: a tick, the name, what happened. Only rows
// on screen are built, so five thousand files are no more work than ten.
#pragma once

#include "git/changes_draft.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>

namespace guoi::git {

inline constexpr std::string_view kChangesList = "changes list"; // its key, for the keyboard and the scroll

struct ChangesList {
    const std::string& root;
    const Status& status;
    const Draft& draft;
    std::string shown; // the file whose difference is on screen
    int cursor = -1;   // the row the keyboard is on
    bamboo::Rect area; // of the last frame
    std::function<void(int row)> show;
    std::function<void(int row)> flip; // in or out of the commit
    std::function<void(int row, float x, float y)> menu;
    std::function<void(bamboo::Rect)> laid_out;
    std::function<bool(int key, int mods)> press;
};
[[nodiscard]] bamboo::Element changes_list(bamboo::Ui& ui, const ChangesList& list);

} // namespace guoi::git
