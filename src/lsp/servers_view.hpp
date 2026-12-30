// Where the user meets the language servers themselves: one line in the status
// bar when something needs attention, and the page with all of them.
#pragma once

#include "lsp/servers.hpp"

#include <bamboo/core/app.hpp>

#include <optional>

namespace guoi::lsp {

// Nothing when there is nothing to say. Else a short line such as "Get smart
// help for Python"; a click explains what would be installed and asks.
[[nodiscard]] std::optional<bamboo::Element> server_line(bamboo::Ui& ui, Servers& servers, const syntax::Language& language);

// Every language with a server: its state, Install, Remove. Part of the settings.
[[nodiscard]] bamboo::Element servers_page(bamboo::Ui& ui, Servers& servers);

} // namespace guoi::lsp
