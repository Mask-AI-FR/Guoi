// The part of the settings page with all commands and their keys.
#pragma once

#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <vector>

namespace guoi::settings {

[[nodiscard]] bamboo::Element shortcuts_view(bamboo::Ui& ui, const std::vector<keys::Command>& commands);

} // namespace guoi::settings
