// What the tabs are called.
#pragma once

#include <string>
#include <vector>

namespace guoi::terminal {

class Session;

// The program that runs in it, or else the folder the shell is in. Empty once
// the shell has ended.
[[nodiscard]] std::string name_of(const Session& session);
[[nodiscard]] std::string name_of_folder(const std::string& folder);
// "shop", "shop 2": two tabs with one name could not be told apart.
[[nodiscard]] std::vector<std::string> told_apart(std::vector<std::string> names);

} // namespace guoi::terminal
