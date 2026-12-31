// The grid of theme previews on the Settings page: dark themes, then light ones.
#pragma once

#include <bamboo/core/app.hpp>

namespace guoi::settings {

[[nodiscard]] bamboo::Element theme_cards(bamboo::Ui& ui);

} // namespace guoi::settings
