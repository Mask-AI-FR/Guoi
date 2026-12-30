// Which lines in the settings of a folder make Git start a program, and the name of
// that program for people.
#pragma once

#include "git/git_command.hpp"

#include <string>
#include <string_view>

namespace guoi::git {

// What Git would start because of this line. Empty: nothing.
[[nodiscard]] std::string started_by(const Setting& line);

// "run.sh" for "~/bin/run.sh --fast". The rest is left out: people keep passwords
// there.
[[nodiscard]] std::string program_in(std::string_view command);

// An address can be a command: "ext::sh -c ...". Empty when it is a usual one.
[[nodiscard]] std::string command_in_address(std::string_view address);

} // namespace guoi::git
