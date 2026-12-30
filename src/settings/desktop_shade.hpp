// Dark or light: what the desktop says, for people who let it decide.
#pragma once

#include "look/tokens.hpp"

#include <functional>
#include <optional>
#include <string_view>

namespace guoi::settings {

// Asks in the background; `answer` runs on the window thread. Nothing when the
// desktop does not know such a choice.
void ask_desktop(std::function<void(std::optional<look::Shade>)> answer);
// The answer in what the asking program printed, such as "v u 1".
[[nodiscard]] std::optional<look::Shade> shade_in(std::string_view printed);

} // namespace guoi::settings
