// The messages at the bottom right. Others show one with say() from widgets.hpp.
#pragma once

#include <bamboo/core/app.hpp>

namespace guoi::look {

// The messages on screen, newest at the bottom; an invalid element for none.
[[nodiscard]] bamboo::Element messages_view(bamboo::Ui& ui);
void close_messages();

} // namespace guoi::look
