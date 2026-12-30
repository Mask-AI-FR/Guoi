// The small words that say what the thing under the pointer is.
#pragma once

#include <bamboo/core/app.hpp>

namespace guoi::look {

// The thing was used: whoever clicks it knows what it is. The tip stays away
// until the pointer has left and come back.
void hide_tip();
// The tip to show now, or nothing (an invalid element).
[[nodiscard]] bamboo::Element tip_view(bamboo::Ui& ui);

} // namespace guoi::look
