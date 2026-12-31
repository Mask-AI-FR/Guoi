// Where the user meets the language servers themselves: one line in the status
// bar when something needs attention, and the page with all of them.
#pragma once

#include "lsp/servers.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace guoi::lsp {

// A short line such as "Get smart help for Python"; a click explains what would
// be installed and asks. The status bar draws it like its other parts.
struct ServerLine {
    std::string words;
    std::string_view icon;
    std::string tip;
    std::function<void()> click; // may be empty
};
// Nothing when there is nothing to say.
[[nodiscard]] std::optional<ServerLine> server_line(bamboo::Ui& ui, Servers& servers, const syntax::Language& language);

// Every language with a server: its state, Install, Remove. Part of the settings.
[[nodiscard]] bamboo::Element servers_page(bamboo::Ui& ui, Servers& servers);

} // namespace guoi::lsp
