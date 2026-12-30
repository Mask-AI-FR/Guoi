// "Let this project run its own programs?": asked before Git changes something in a
// folder that brought programs along, once for each folder.
#pragma once

#include "git/own_programs.hpp"

#include <functional>
#include <string>

namespace guoi::git {

// `folder` is its name. `action` is what somebody pressed, such as "Commit": the same
// word is the yes, and then `go_on` runs. After "Not now" and Escape nothing does.
void ask_about_programs(const std::string& folder, const OwnPrograms& found, const std::string& action, std::function<void()> go_on);

// The yes held this once, but could not be written down.
void say_yes_is_not_kept(const std::string& reason);

} // namespace guoi::git
