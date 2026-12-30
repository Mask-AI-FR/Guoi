// Smart help that is not there: says what is going on, or asks first when
// something would be downloaded, or parts of a project would run.
#pragma once

#include "lsp/servers.hpp"

#include <bamboo/core/app.hpp>

#include <string>

namespace guoi::lsp {

// One of the questions below, or a short message when nothing can be done now.
void offer(Servers& servers, const syntax::Language& language);

// `language` is its name, for people. `ui` is for copying a command; without it
// the question has no button for that.
void ask_to_install(Servers& servers, const Info& info, const std::string& language, bamboo::Ui* ui = nullptr);
void ask_to_trust(Servers& servers, const Info& info, const std::string& language);
void ask_to_start_again(Servers& servers, const syntax::Language& language, const Info& info);
// It works, but reported an error by itself. Shown once for the same words.
void show_trouble(Servers& servers, const syntax::Language& language, const Info& info);
[[nodiscard]] bool trouble_is_new(const Info& info);

// "Not now" to the first two holds until Guoi starts again.
[[nodiscard]] bool was_refused(const Info& info);

} // namespace guoi::lsp
