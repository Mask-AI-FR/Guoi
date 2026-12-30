// What a server suggests, read into the items of the list.
#pragma once

#include "complete/completer.hpp"
#include "lsp/conversation.hpp"
#include "lsp/positions.hpp"

namespace guoi::lsp {

// The origin of each item is the server's own form of it (a json::Value that
// lives as long as the item), for asking more about it later.
[[nodiscard]] complete::Answer read_suggestions(const Conversation::Params& result, Places& places, const syntax::Language& language);
// Adds what completionItem/resolve found out.
[[nodiscard]] complete::Item with_details(complete::Item item, const json::Value& result, Places& places, const syntax::Language& language);

} // namespace guoi::lsp
