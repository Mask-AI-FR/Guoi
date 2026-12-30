// The programs a folder makes Git start: hooks, and lines in its own settings.
// They came with the folder, maybe from a stranger. So before Git changes something
// there for the first time, somebody is asked whether they may run.
#pragma once

#include "platform/result.hpp"

#include <string>
#include <vector>

namespace guoi::git {

struct OwnPrograms {
    std::vector<std::string> names; // for people: "pre-commit", "the scripts in .husky"
    std::string problem;            // what Guoi could not look at; empty: nothing

    // Fails closed: what nobody could look at is asked about as well.
    [[nodiscard]] bool any() const { return !names.empty() || !problem.empty(); }
};

// Reads files and starts none of these programs. Empty for a folder somebody
// trusts already. Helper threads only.
[[nodiscard]] OwnPrograms own_programs(const std::string& root);

// The yes. It holds for language servers in this folder too.
[[nodiscard]] platform::Result<platform::Done> trust_programs(const std::string& root);

} // namespace guoi::git
